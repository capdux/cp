// Source: crates.io/url (https://github.com/servo/rust-url)
// Host parsing, IPv4/IPv6 address representation & RFC 5952 serialization.
// 1:1 parity with `url-2.5.8/src/host.rs`.

import { isDigit, isHexDigit } from "cap:ascii";
import { bytesEq } from "cap:bin";
import { domain_to_ascii_cow, AsciiDenyList } from "../../idna/src/index.cp";
import {
    ParseError,
    EncodeSetKind,
    shouldPercentEncode,
    hexDigitUpper,
    hexDigitValue,
    percentDecodeBytes,
    FEATURE_SERDE,
} from "./parser_types.cp";

// ============================================================================
// IPv4 / IPv6 / IpAddr Types (matching `core::net::{Ipv4Addr, Ipv6Addr, IpAddr}`)
// ============================================================================

/// An IPv4 address (`core::net::Ipv4Addr` parity).
///
/// Represented as four octets in network byte order (big-endian).
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Ipv4Addr {
    pub octets_buf: [4]u8,

    /// Creates a new IPv4 address from four 8-bit octets.
    pub static fn new(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        return Ipv4Addr { octets_buf: [a, b, c, d] };
    }

    /// Creates an IPv4 address from a big-endian `u32` integer (`Ipv4Addr::from(u32)`).
    pub static fn fromU32(ip: u32): Ipv4Addr {
        return Ipv4Addr {
            octets_buf: [
                ((ip >> 24) & 0xFF) as u8,
                ((ip >> 16) & 0xFF) as u8,
                ((ip >> 8) & 0xFF) as u8,
                (ip & 0xFF) as u8,
            ],
        };
    }

    /// Returns the four octets of this IPv4 address.
    pub fn octets(): [4]u8 {
        return _.octets_buf;
    }

    /// Converts this IPv4 address to a big-endian `u32`.
    pub fn toU32(): u32 {
        return ((_.octets_buf[0] as u32) << 24)
            | ((_.octets_buf[1] as u32) << 16)
            | ((_.octets_buf[2] as u32) << 8)
            | (_.octets_buf[3] as u32);
    }

    /// Returns `true` if this is the loopback address (`127.0.0.0/8`).
    pub fn isLoopback(): bool {
        return _.octets_buf[0] == 127;
    }

    /// Returns `true` if this is the unspecified address (`0.0.0.0`).
    pub fn isUnspecified(): bool {
        return _.octets_buf[0] == 0 && _.octets_buf[1] == 0
            && _.octets_buf[2] == 0 && _.octets_buf[3] == 0;
    }

    /// Formats this IPv4 address as dotted-decimal into `out`, returning bytes written.
    pub fn formatInto(out: []u8): usize {
        let pos: usize = 0;
        let i: usize = 0;
        while (i < 4) {
            if (i > 0) {
                if (pos >= out.len) { return pos; }
                out[pos] = 0x2E;
                pos = pos + 1;
            }
            const v = _.octets_buf[i];
            if (v >= 100) {
                if (pos + 3 > out.len) { return pos; }
                out[pos] = (48 + (v / 100)) as u8;
                out[pos + 1] = (48 + ((v / 10) % 10)) as u8;
                out[pos + 2] = (48 + (v % 10)) as u8;
                pos = pos + 3;
            } else if (v >= 10) {
                if (pos + 2 > out.len) { return pos; }
                out[pos] = (48 + (v / 10)) as u8;
                out[pos + 1] = (48 + (v % 10)) as u8;
                pos = pos + 2;
            } else {
                if (pos + 1 > out.len) { return pos; }
                out[pos] = (48 + v) as u8;
                pos = pos + 1;
            }
            i = i + 1;
        }
        return pos;
    }
}

/// An IPv6 address (`core::net::Ipv6Addr` parity).
///
/// Represented as eight 16-bit segments in network byte order.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Ipv6Addr {
    pub segs: [8]u16,

    /// Creates a new IPv6 address from eight 16-bit segments.
    pub static fn new(
        a: u16,
        b: u16,
        c: u16,
        d: u16,
        e: u16,
        f: u16,
        g: u16,
        h: u16,
    ): Ipv6Addr {
        return Ipv6Addr { segs: [a, b, c, d, e, f, g, h] };
    }

    /// Returns the eight 16-bit segments of this IPv6 address.
    pub fn segments(): [8]u16 {
        return _.segs;
    }

    /// Returns `true` if this is the loopback address (`::1`).
    pub fn isLoopback(): bool {
        return _.segs[0] == 0 && _.segs[1] == 0 && _.segs[2] == 0 && _.segs[3] == 0
            && _.segs[4] == 0 && _.segs[5] == 0 && _.segs[6] == 0 && _.segs[7] == 1;
    }

    /// Returns `true` if this is the unspecified address (`::`).
    pub fn isUnspecified(): bool {
        return _.segs[0] == 0 && _.segs[1] == 0 && _.segs[2] == 0 && _.segs[3] == 0
            && _.segs[4] == 0 && _.segs[5] == 0 && _.segs[6] == 0 && _.segs[7] == 0;
    }

    /// Formats this IPv6 address per RFC 5952 (lowercase hex with maximal `::` compression)
    /// into `out`, returning bytes written.
    pub fn formatInto(out: []u8): usize {
        return write_ipv6(_, out);
    }
}

/// Either an IPv4 or IPv6 address (`core::net::IpAddr` parity).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IpAddr {
    /// An IPv4 address.
    V4(Ipv4Addr),
    /// An IPv6 address.
    V6(Ipv6Addr),
}

// ============================================================================
// HostInternal & Host (`url-2.5.8/src/host.rs:23-213`)
// ============================================================================

/// Internal compact representation of a URL's host stored inside `Url`.
///
/// Mirrors `url::host::HostInternal` (`url-2.5.8/src/host.rs:25-30`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub enum HostInternal {
    /// No host present (e.g. `cannot-be-a-base` URL or empty `file:` host).
    None,
    /// A DNS domain or opaque host stored in `Url.serialization[host_start..host_end]`.
    Domain,
    /// An IPv4 address.
    Ipv4(Ipv4Addr),
    /// An IPv6 address.
    Ipv6(Ipv6Addr),
}

/// Discriminant for `Host` variants.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HostKind {
    Domain,
    Ipv4,
    Ipv6,
}

/// The host name of a URL (`url::Host` parity).
///
/// Stores either:
/// - `Domain`: DNS domain name (punycode-encoded per IDNA for special URLs, or
///   percent-encoded opaque host for non-special URLs) in a 256-byte inline buffer.
/// - `Ipv4`: IPv4 address serialized as four decimal integers separated by `.`.
/// - `Ipv6`: IPv6 address serialized in `[...]` per RFC 5952.
@[Copy, Clone, Debug]
pub struct Host {
    pub kind: HostKind,
    pub domain_buf: [256]u8,
    pub domain_len: usize,
    pub ipv4: Ipv4Addr,
    pub ipv6: Ipv6Addr,

    /// Constructs a `Host` of kind `Domain` from a byte slice.
    pub static fn domain(s: []const u8): Host {
        let h = Host {
            kind: HostKind.Domain,
            domain_buf: undefined,
            domain_len: 0,
            ipv4: Ipv4Addr.new(0, 0, 0, 0),
            ipv6: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
        };
        const copy_len = if (s.len <= 256) { s.len } else { 256 };
        if (copy_len > 0) {
            @memcpy(h.domain_buf[0..copy_len], s[0..copy_len]);
        }
        h.domain_len = copy_len;
        return h;
    }

    /// Constructs a `Host` of kind `Ipv4`.
    pub static fn fromIpv4(addr: Ipv4Addr): Host {
        return Host {
            kind: HostKind.Ipv4,
            domain_buf: undefined,
            domain_len: 0,
            ipv4: addr,
            ipv6: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
        };
    }

    /// Constructs a `Host` of kind `Ipv6`.
    pub static fn fromIpv6(addr: Ipv6Addr): Host {
        return Host {
            kind: HostKind.Ipv6,
            domain_buf: undefined,
            domain_len: 0,
            ipv4: Ipv4Addr.new(0, 0, 0, 0),
            ipv6: addr,
        };
    }

    /// Returns `true` if this host is a domain name.
    pub fn isDomain(): bool {
        return match (_.kind) {
            HostKind.Domain => true,
            _ => false,
        };
    }

    /// Returns `true` if this host is an IPv4 address.
    pub fn isIpv4(): bool {
        return match (_.kind) {
            HostKind.Ipv4 => true,
            _ => false,
        };
    }

    /// Returns `true` if this host is an IPv6 address.
    pub fn isIpv6(): bool {
        return match (_.kind) {
            HostKind.Ipv6 => true,
            _ => false,
        };
    }

    /// Returns the domain string slice if `kind == HostKind.Domain`, else empty slice.
    pub fn domainStr(): []const u8 {
        if (_.isDomain()) {
            return _.domain_buf[0.._.domain_len];
        }
        return _.domain_buf[0..0];
    }

    /// Converts this `Host` into a compact `HostInternal`.
    ///
    /// Mirrors `impl From<Host<Cow<'_, str>>> for HostInternal` (`host.rs:32-41`).
    pub fn toInternal(): HostInternal {
        return match (_.kind) {
            HostKind.Domain => if (_.domain_len == 0) { HostInternal.None } else { HostInternal.Domain },
            HostKind.Ipv4 => HostInternal.Ipv4(_.ipv4),
            HostKind.Ipv6 => HostInternal.Ipv6(_.ipv6),
        };
    }

    /// Compares two `Host` values for equality (`PartialEq<Host<T>> for Host<S>`).
    pub fn equals(other: Host): bool {
        return match (_.kind) {
            HostKind.Domain => other.isDomain() && bytesEq(_.domain_buf[0.._.domain_len], other.domain_buf[0..other.domain_len]),
            HostKind.Ipv4 => other.isIpv4() && _.ipv4.toU32() == other.ipv4.toU32(),
            HostKind.Ipv6 => {
                if (!other.isIpv6()) {
                    return false;
                }
                let i: usize = 0;
                while (i < 8) {
                    if (_.ipv6.segs[i] != other.ipv6.segs[i]) {
                        return false;
                    }
                    i = i + 1;
                }
                return true;
            },
        };
    }

    /// Formats this `Host` into `out` (`fmt::Display for Host<S>` parity),
    /// wrapping IPv6 addresses in `[` and `]`.
    pub fn formatInto(out: []u8): usize {
        return match (_.kind) {
            HostKind.Domain => {
                const n = if (_.domain_len <= out.len) { _.domain_len } else { out.len };
                if (n > 0) {
                    @memcpy(out[0..n], _.domain_buf[0..n]);
                }
                return n;
            },
            HostKind.Ipv4 => _.ipv4.formatInto(out),
            HostKind.Ipv6 => {
                if (out.len < 2) {
                    return 0;
                }
                out[0] = 0x5B; // '['
                const body_len = write_ipv6(_.ipv6, out[1..out.len]);
                const end_pos = 1 + body_len;
                if (end_pos < out.len) {
                    out[end_pos] = 0x5D; // ']'
                    return end_pos + 1;
                }
                return end_pos;
            },
        };
    }

    /// Parse a host: either an IPv6 address in `[]` square brackets, an IPv4 address, or a domain.
    ///
    /// <https://url.spec.whatwg.org/#host-parsing>
    pub static fn parse(input: []const u8): HostParseResult {
        return parseHostCow(input);
    }

    /// Parse an opaque host for non-special URLs.
    ///
    /// <https://url.spec.whatwg.org/#concept-opaque-host-parser>
    pub static fn parse_opaque(input: []const u8): HostParseResult {
        return parseOpaqueHostCow(input);
    }
}

/// Result of parsing a `Host`, carrying either the parsed `Host` or a `ParseError`.
@[Copy, Clone, Debug]
pub struct HostParseResult {
    pub ok: bool,
    pub host: Host,
    pub err: ParseError,

    pub static fn success(h: Host): HostParseResult {
        return HostParseResult {
            ok: true,
            host: h,
            err: ParseError.EmptyHost,
        };
    }

    pub static fn failure(e: ParseError): HostParseResult {
        return HostParseResult {
            ok: false,
            host: Host.domain(""),
            err: e,
        };
    }
}

/// Trait for formatting host types (`core::fmt::Display` parity).
pub trait HostFormat {
    /// Serializes the host into `out`, returning the number of bytes written.
    pub fn write_host(out: []u8): usize;
}

impl HostFormat for Host {
    pub fn write_host(out: []u8): usize {
        return _.formatInto(out);
    }
}

// ============================================================================
// Host Parsing Algorithms (`url-2.5.8/src/host.rs:91-184`)
// ============================================================================

/// Internal WHATWG host parser (`Host::parse_cow` parity).
pub fn parseHostCow(input: []const u8): HostParseResult {
    if (input.len > 0 && input[0] == 0x5B) {
        if (input.len < 2 || input[input.len - 1] != 0x5D) {
            return HostParseResult.failure(ParseError.InvalidIpv6Address);
        }
        const ipv6_res = parse_ipv6addr(input[1..(input.len - 1)]);
        if (!ipv6_res.ok) {
            return HostParseResult.failure(ipv6_res.err);
        }
        return HostParseResult.success(Host.fromIpv6(ipv6_res.addr));
    }

    let decoded_buf: [512]u8 = undefined;
    const decoded_len = percentDecodeBytes(input, decoded_buf[0..512]);
    const decoded = decoded_buf[0..decoded_len];

    let ascii_buf: [512]u8 = undefined;
    if (ascii_len := domain_to_ascii_cow(decoded, AsciiDenyList.url(), ascii_buf[0..512])) {
        const domain = ascii_buf[0..ascii_len];
        if (domain.len == 0) {
            return HostParseResult.failure(ParseError.EmptyHost);
        }
        if (ends_in_a_number(domain)) {
            const v4_res = parse_ipv4addr(domain);
            if (!v4_res.ok) {
                return HostParseResult.failure(v4_res.err);
            }
            return HostParseResult.success(Host.fromIpv4(v4_res.addr));
        }
        return HostParseResult.success(Host.domain(domain));
    }
    return HostParseResult.failure(ParseError.IdnaError);
}

/// Returns `true` if byte `b` is a forbidden host code point for opaque hosts.
pub fn isForbiddenOpaqueHostByte(b: u8): bool {
    return b == 0x00 || b == 0x09 || b == 0x0A || b == 0x0D || b == 0x20
        || b == 0x23 || b == 0x2F || b == 0x3A || b == 0x3C || b == 0x3E
        || b == 0x3F || b == 0x40 || b == 0x5B || b == 0x5C || b == 0x5D
        || b == 0x5E || b == 0x7C;
}

/// Internal WHATWG opaque host parser (`Host::parse_opaque_cow` parity).
pub fn parseOpaqueHostCow(input: []const u8): HostParseResult {
    if (input.len > 0 && input[0] == 0x5B) {
        if (input.len < 2 || input[input.len - 1] != 0x5D) {
            return HostParseResult.failure(ParseError.InvalidIpv6Address);
        }
        const ipv6_res = parse_ipv6addr(input[1..(input.len - 1)]);
        if (!ipv6_res.ok) {
            return HostParseResult.failure(ipv6_res.err);
        }
        return HostParseResult.success(Host.fromIpv6(ipv6_res.addr));
    }

    let i: usize = 0;
    while (i < input.len) {
        if (isForbiddenOpaqueHostByte(input[i])) {
            return HostParseResult.failure(ParseError.InvalidDomainCharacter);
        }
        i = i + 1;
    }

    // Percent-encode CONTROLS set (0x00..=0x1F and >= 0x7F)
    let enc_buf: [256]u8 = undefined;
    let pos: usize = 0;
    i = 0;
    while (i < input.len) {
        const b = input[i];
        if (shouldPercentEncode(b, EncodeSetKind.Controls)) {
            if (pos + 3 > 256) {
                break;
            }
            enc_buf[pos] = 0x25;
            enc_buf[pos + 1] = hexDigitUpper((b >> 4) & 0x0F);
            enc_buf[pos + 2] = hexDigitUpper(b & 0x0F);
            pos = pos + 3;
        } else {
            if (pos + 1 > 256) {
                break;
            }
            enc_buf[pos] = b;
            pos = pos + 1;
        }
        i = i + 1;
    }
    return HostParseResult.success(Host.domain(enc_buf[0..pos]));
}

// ============================================================================
// IPv6 Serialization & Migrated `macro_rules! finish_sequence!` (`host.rs:214-273`)
// ============================================================================

/// State for tracking the longest zero sequence in an IPv6 address.
@[Copy, Clone, Debug]
struct ZeroSeqState {
    pub longest: i32,
    pub longest_length: i32,
    pub start: i32,
}

/// Ported from Rust `macro_rules! finish_sequence!` (`url-2.5.8/src/host.rs:244-254`).
///
/// Finalizes an in-progress run of zero 16-bit IPv6 pieces ending at `end_idx`,
/// updating `state.longest` and `state.longest_length` if this run is strictly longer.
pub fn finishSequence(state: *ZeroSeqState, end_idx: i32) {
    if (state.*.start >= 0) {
        const length = end_idx - state.*.start;
        if (length > state.*.longest_length) {
            state.*.longest = state.*.start;
            state.*.longest_length = length;
        }
    }
}

/// Pair of `(compress_start, compress_end)` indices for RFC 5952 IPv6 zero compression.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ZeroSequenceRange {
    pub start: i32,
    pub end: i32,
}

/// Finds the longest run of two or more consecutive zero pieces in an IPv6 address.
///
/// <https://url.spec.whatwg.org/#concept-ipv6-serializer> steps 2 and 3.
pub fn longest_zero_sequence(pieces: [8]u16): ZeroSequenceRange {
    let state = ZeroSeqState {
        longest: -1,
        longest_length: -1,
        start: -1,
    };
    let i: i32 = 0;
    while (i < 8) {
        if (pieces[i as usize] == 0) {
            if (state.start < 0) {
                state.start = i;
            }
        } else {
            finishSequence(&state, i);
            state.start = -1;
        }
        i = i + 1;
    }
    finishSequence(&state, 8);
    // Step 3: ignore lone zeroes
    if (state.longest_length < 2) {
        return ZeroSequenceRange { start: -1, end: -2 };
    }
    return ZeroSequenceRange {
        start: state.longest,
        end: state.longest + state.longest_length,
    };
}

/// Formats a `u16` in lowercase hexadecimal without leading zeroes into `out`.
fn writeLowerHexU16(val: u16, out: []u8, pos: *usize) {
    let tmp: [4]u8 = undefined;
    let n: usize = 0;
    let v = val;
    if (v == 0) {
        if (pos.* < out.len) {
            out[pos.*] = 48;
            pos.* = pos.* + 1;
        }
        return;
    }
    while (v > 0) {
        const nib = (v & 0xF) as u8;
        tmp[n] = if (nib < 10) { (48 + nib) as u8 } else { (87 + nib) as u8 };
        v = v >> 4;
        n = n + 1;
    }
    while (n > 0) {
        n = n - 1;
        if (pos.* < out.len) {
            out[pos.*] = tmp[n];
            pos.* = pos.* + 1;
        }
    }
}

/// Serializes an `Ipv6Addr` per RFC 5952 into `out`, returning bytes written.
///
/// Mirrors `write_ipv6` (`url-2.5.8/src/host.rs:214-237`).
pub fn write_ipv6(addr: Ipv6Addr, out: []u8): usize {
    const segments = addr.segments();
    const range = longest_zero_sequence(segments);
    let pos: usize = 0;
    let i: i32 = 0;
    while (i < 8) {
        if (i == range.start) {
            if (pos < out.len) {
                out[pos] = 0x3A; // ':'
                pos = pos + 1;
            }
            if (i == 0 && pos < out.len) {
                out[pos] = 0x3A; // ':'
                pos = pos + 1;
            }
            if (range.end < 8) {
                i = range.end;
            } else {
                break;
            }
        }
        writeLowerHexU16(segments[i as usize], out, &pos);
        if (i < 7 && pos < out.len) {
            out[pos] = 0x3A; // ':'
            pos = pos + 1;
        }
        i = i + 1;
    }
    return pos;
}

// ============================================================================
// IPv4 & IPv6 Parsing (`url-2.5.8/src/host.rs:275-512`)
// ============================================================================

/// Result of parsing a single IPv4 numeric component.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Ipv4NumberResult {
    /// `true` if the syntax was a valid IPv4 number (even if it overflowed `u32`).
    pub ok: bool,
    /// `true` if the value overflowed `u32` (maps to Rust `Ok(None)`).
    pub overflow: bool,
    /// Parsed `u32` value when `ok && !overflow`.
    pub value: u32,
}

/// <https://url.spec.whatwg.org/#ipv4-number-parser>
///
/// Returns `ok=true, overflow=true` when the input is a valid number that overflows `u32`.
pub fn parse_ipv4number(input_in: []const u8): Ipv4NumberResult {
    let input = input_in;
    if (input.len == 0) {
        return Ipv4NumberResult { ok: false, overflow: false, value: 0 };
    }

    let radix: u64 = 10;
    if (input.len >= 2 && input[0] == 0x30 && (input[1] == 0x78 || input[1] == 0x58)) {
        input = input[2..input.len];
        radix = 16;
    } else if (input.len >= 2 && input[0] == 0x30) {
        input = input[1..input.len];
        radix = 8;
    }

    if (input.len == 0) {
        return Ipv4NumberResult { ok: true, overflow: false, value: 0 };
    }

    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        let valid = false;
        if (radix == 8) {
            valid = c >= 0x30 && c <= 0x37;
        } else if (radix == 10) {
            valid = isDigit(c);
        } else {
            valid = isHexDigit(c);
        }
        if (!valid) {
            return Ipv4NumberResult { ok: false, overflow: false, value: 0 };
        }
        i = i + 1;
    }

    let acc: u64 = 0;
    let overflowed = false;
    i = 0;
    while (i < input.len) {
        const d = hexDigitValue(input[i]) as u64;
        if (!overflowed) {
            acc = acc * radix + d;
            if (acc > 0xFFFFFFFF) {
                overflowed = true;
            }
        }
        i = i + 1;
    }

    if (overflowed) {
        return Ipv4NumberResult { ok: true, overflow: true, value: 0 };
    }
    return Ipv4NumberResult { ok: true, overflow: false, value: acc as u32 };
}

/// <https://url.spec.whatwg.org/#ends-in-a-number-checker>
pub fn ends_in_a_number(input: []const u8): bool {
    if (input.len == 0) {
        return false;
    }
    let end = input.len;
    if (input[end - 1] == 0x2E) {
        end = end - 1;
        if (end == 0) {
            return false;
        }
    }
    let start = end;
    while (start > 0 && input[start - 1] != 0x2E) {
        start = start - 1;
    }
    const last = input[start..end];
    if (last.len == 0) {
        return false;
    }
    let all_digits = true;
    let i: usize = 0;
    while (i < last.len) {
        if (!isDigit(last[i])) {
            all_digits = false;
            break;
        }
        i = i + 1;
    }
    if (all_digits) {
        return true;
    }
    const res = parse_ipv4number(last);
    return res.ok;
}

/// Result of parsing an IPv4 address.
@[Copy, Clone, Debug]
pub struct Ipv4ParseResult {
    pub ok: bool,
    pub addr: Ipv4Addr,
    pub err: ParseError,
}

/// <https://url.spec.whatwg.org/#concept-ipv4-parser>
pub fn parse_ipv4addr(input: []const u8): Ipv4ParseResult {
    let numbers: [5]u32 = [0, 0, 0, 0, 0];
    let num_count: usize = 0;

    let end = input.len;
    if (end > 0 && input[end - 1] == 0x2E) {
        end = end - 1;
    }
    if (end == 0) {
        return Ipv4ParseResult {
            ok: false,
            addr: Ipv4Addr.new(0, 0, 0, 0),
            err: ParseError.InvalidIpv4Address,
        };
    }

    let pos: usize = 0;
    while (pos <= end) {
        let dot = pos;
        while (dot < end && input[dot] != 0x2E) {
            dot = dot + 1;
        }
        if (num_count >= 4) {
            return Ipv4ParseResult {
                ok: false,
                addr: Ipv4Addr.new(0, 0, 0, 0),
                err: ParseError.InvalidIpv4Address,
            };
        }
        const part = input[pos..dot];
        const parsed = parse_ipv4number(part);
        if (!parsed.ok || parsed.overflow) {
            return Ipv4ParseResult {
                ok: false,
                addr: Ipv4Addr.new(0, 0, 0, 0),
                err: ParseError.InvalidIpv4Address,
            };
        }
        numbers[num_count] = parsed.value;
        num_count = num_count + 1;
        if (dot == end) {
            break;
        }
        pos = dot + 1;
    }

    if (num_count == 0) {
        return Ipv4ParseResult {
            ok: false,
            addr: Ipv4Addr.new(0, 0, 0, 0),
            err: ParseError.InvalidIpv4Address,
        };
    }

    const prefix_count = num_count - 1;
    let ipv4: u32 = numbers[prefix_count];
    const shift_bits: u5 = (8 * prefix_count) as u5;
    const max_last: u32 = (0xFFFFFFFF as u32) >> shift_bits;
    if (ipv4 > max_last) {
        return Ipv4ParseResult {
            ok: false,
            addr: Ipv4Addr.new(0, 0, 0, 0),
            err: ParseError.InvalidIpv4Address,
        };
    }

    let i: usize = 0;
    while (i < prefix_count) {
        if (numbers[i] > 255) {
            return Ipv4ParseResult {
                ok: false,
                addr: Ipv4Addr.new(0, 0, 0, 0),
                err: ParseError.InvalidIpv4Address,
            };
        }
        const oct_shift: u5 = (8 * (3 - i)) as u5;
        ipv4 = ipv4 + (numbers[i] << oct_shift);
        i = i + 1;
    }

    return Ipv4ParseResult {
        ok: true,
        addr: Ipv4Addr.fromU32(ipv4),
        err: ParseError.EmptyHost,
    };
}

/// Result of parsing an IPv6 address.
@[Copy, Clone, Debug]
pub struct Ipv6ParseResult {
    pub ok: bool,
    pub addr: Ipv6Addr,
    pub err: ParseError,
}

/// <https://url.spec.whatwg.org/#concept-ipv6-parser>
pub fn parse_ipv6addr(input: []const u8): Ipv6ParseResult {
    const len = input.len;
    let is_ip_v4 = false;
    let pieces: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
    let piece_pointer: usize = 0;
    let compress_pointer: usize? = null;
    let i: usize = 0;

    if (len < 2) {
        return Ipv6ParseResult {
            ok: false,
            addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
            err: ParseError.InvalidIpv6Address,
        };
    }

    if (input[0] == 0x3A) {
        if (input[1] != 0x3A) {
            return Ipv6ParseResult {
                ok: false,
                addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                err: ParseError.InvalidIpv6Address,
            };
        }
        i = 2;
        piece_pointer = 1;
        compress_pointer = 1;
    }

    while (i < len) {
        if (piece_pointer == 8) {
            return Ipv6ParseResult {
                ok: false,
                addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                err: ParseError.InvalidIpv6Address,
            };
        }
        if (input[i] == 0x3A) {
            if (compress_pointer != null) {
                return Ipv6ParseResult {
                    ok: false,
                    addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                    err: ParseError.InvalidIpv6Address,
                };
            }
            i = i + 1;
            piece_pointer = piece_pointer + 1;
            compress_pointer = piece_pointer;
            continue;
        }
        const start = i;
        const end = if (start + 4 < len) { start + 4 } else { len };
        let value: u16 = 0;
        while (i < end) {
            const d = hexDigitValue(input[i]);
            if (d >= 0) {
                value = value * 16 + (d as u16);
                i = i + 1;
            } else {
                break;
            }
        }
        if (i < len) {
            if (input[i] == 0x2E) {
                if (i == start || piece_pointer > 6) {
                    return Ipv6ParseResult {
                        ok: false,
                        addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                        err: ParseError.InvalidIpv6Address,
                    };
                }
                i = start;
                is_ip_v4 = true;
            } else if (input[i] == 0x3A) {
                i = i + 1;
                if (i == len) {
                    return Ipv6ParseResult {
                        ok: false,
                        addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                        err: ParseError.InvalidIpv6Address,
                    };
                }
            } else {
                return Ipv6ParseResult {
                    ok: false,
                    addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                    err: ParseError.InvalidIpv6Address,
                };
            }
        }
        if (is_ip_v4) {
            break;
        }
        pieces[piece_pointer] = value;
        piece_pointer = piece_pointer + 1;
    }

    if (is_ip_v4) {
        if (piece_pointer > 6) {
            return Ipv6ParseResult {
                ok: false,
                addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                err: ParseError.InvalidIpv6Address,
            };
        }
        let numbers_seen: usize = 0;
        while (i < len) {
            if (numbers_seen > 0) {
                if (numbers_seen < 4 && i < len && input[i] == 0x2E) {
                    i = i + 1;
                } else {
                    return Ipv6ParseResult {
                        ok: false,
                        addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                        err: ParseError.InvalidIpv6Address,
                    };
                }
            }

            let has_piece = false;
            let ipv4_piece: u16 = 0;
            while (i < len) {
                const c = input[i];
                if (c < 0x30 || c > 0x39) {
                    break;
                }
                const digit = (c - 0x30) as u16;
                if (!has_piece) {
                    ipv4_piece = digit;
                    has_piece = true;
                } else if (ipv4_piece == 0) {
                    return Ipv6ParseResult {
                        ok: false,
                        addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                        err: ParseError.InvalidIpv6Address,
                    };
                } else {
                    ipv4_piece = ipv4_piece * 10 + digit;
                    if (ipv4_piece > 255) {
                        return Ipv6ParseResult {
                            ok: false,
                            addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                            err: ParseError.InvalidIpv6Address,
                        };
                    }
                }
                i = i + 1;
            }

            if (!has_piece) {
                return Ipv6ParseResult {
                    ok: false,
                    addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                    err: ParseError.InvalidIpv6Address,
                };
            }
            pieces[piece_pointer] = pieces[piece_pointer] * 256 + ipv4_piece;
            numbers_seen = numbers_seen + 1;

            if (numbers_seen == 2 || numbers_seen == 4) {
                piece_pointer = piece_pointer + 1;
            }
        }

        if (numbers_seen != 4) {
            return Ipv6ParseResult {
                ok: false,
                addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
                err: ParseError.InvalidIpv6Address,
            };
        }
    }

    if (i < len) {
        return Ipv6ParseResult {
            ok: false,
            addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
            err: ParseError.InvalidIpv6Address,
        };
    }

    if (cp := compress_pointer) {
        let swaps = piece_pointer - cp;
        piece_pointer = 7;
        while (swaps > 0) {
            const src_idx = cp + swaps - 1;
            const tmp = pieces[piece_pointer];
            pieces[piece_pointer] = pieces[src_idx];
            pieces[src_idx] = tmp;
            swaps = swaps - 1;
            piece_pointer = piece_pointer - 1;
        }
    } else if (piece_pointer != 8) {
        return Ipv6ParseResult {
            ok: false,
            addr: Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0),
            err: ParseError.InvalidIpv6Address,
        };
    }

    return Ipv6ParseResult {
        ok: true,
        addr: Ipv6Addr.new(
            pieces[0], pieces[1], pieces[2], pieces[3],
            pieces[4], pieces[5], pieces[6], pieces[7],
        ),
        err: ParseError.EmptyHost,
    };
}

/// Optional serde serialization helper for `Host` (`#[cfg(feature = "serde")]`).
@cfg(FEATURE_SERDE)
pub fn serializeHost(h: Host, out: []u8): usize {
    return h.formatInto(out);
}
