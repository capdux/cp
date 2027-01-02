// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/rdata/{a,aaaa,name,mx,soa,txt,srv,null,hinfo,openpgpkey}.rs)
// Basic DNS Resource Record RDATA types with full wire encode/decode, RFC 5952 IPv6 formatting,
// RFC 1035 character-string escaping, and canonical comparison.

import { bytesEq } from "cap:bin";
import { Ipv4Addr, Ipv6Addr } from "cap:net";
import { Base64Variant, encodeToSlice, decodeAlloc } from "cap:base64";
import { ProtoErr, fmtU64Into, fmtStrInto } from "./error.cp";
import {
    BinEncoder,
    BinDecoder,
    compareWireBytes,
    dupeBytes,
    hexNibble,
    encodeHexUpperInto,
} from "./serialize_binary.cp";
import { Name } from "./rr_domain.cp";

import { ManagedVec } from "cap:col";
const std = @import("std");

/// Format a signed 32-bit integer in decimal into `dst` starting at `start_pos`.
pub fn fmtI32Into(dst: []u8, start_pos: usize, val: i32): usize {
    let pos = start_pos;
    if (val < 0) {
        if (pos < dst.len) {
            dst[pos] = '-';
            pos += 1;
        }
        const mag: u64 = (-(val as i64)) as u64;
        return fmtU64Into(dst, pos, mag);
    }
    return fmtU64Into(dst, pos, val as u64);
}

/// Format a 16-bit integer as lowercase hexadecimal without leading zeros.
fn fmtU16HexLowerInto(dst: []u8, start_pos: usize, val: u16): usize {
    const hex = "0123456789abcdef";
    let tmp: [4]u8 = [0; 4];
    let len: usize = 0;
    let v = val;
    if (v == 0) {
        tmp[0] = '0';
        len = 1;
    } else {
        while (v > 0 && len < 4) {
            tmp[len] = hex[(v & 0xF) as usize];
            v = v >> 4;
            len += 1;
        }
    }
    let pos = start_pos;
    let i = len;
    while (i > 0 && pos < dst.len) {
        i -= 1;
        dst[pos] = tmp[i];
        pos += 1;
    }
    return pos;
}

/// Format a DNS `<character-string>` as a double-quoted presentation string with RFC 1035 escapes.
pub fn formatCharStringInto(dst: []u8, start_pos: usize, data: []const u8): ProtoErr!usize {
    let pos = start_pos;
    if (pos >= dst.len) { return error.BufferTooSmall; }
    dst[pos] = '"';
    pos += 1;
    let i: usize = 0;
    while (i < data.len) {
        const b = data[i];
        if (b == '"' || b == '\\') {
            if (pos + 2 > dst.len) { return error.BufferTooSmall; }
            dst[pos] = '\\';
            dst[pos + 1] = b;
            pos += 2;
        } else if (b >= 0x20 && b <= 0x7E) {
            if (pos >= dst.len) { return error.BufferTooSmall; }
            dst[pos] = b;
            pos += 1;
        } else {
            if (pos + 4 > dst.len) { return error.BufferTooSmall; }
            dst[pos] = '\\';
            dst[pos + 1] = ('0' as u8) + (b / 100);
            dst[pos + 2] = ('0' as u8) + ((b / 10) % 10);
            dst[pos + 3] = ('0' as u8) + (b % 10);
            pos += 4;
        }
        i += 1;
    }
    if (pos >= dst.len) { return error.BufferTooSmall; }
    dst[pos] = '"';
    pos += 1;
    return pos;
}

/// Parse an IPv4 address string (`a.b.c.d`) using `cap:net` `Ipv4Addr.parse`.
pub fn parseIpv4Bytes(text: []const u8): ProtoErr![4]u8 {
    if (addr := Ipv4Addr.parse(text)) {
        return addr.octets;
    }
    return error.InvalidIpAddr;
}

/// Format a 4-byte IPv4 address into `dst`.
pub fn formatIpv4BytesInto(dst: []u8, octets: [4]u8): ProtoErr![]const u8 {
    if (dst.len < 15) {
        // Still allow shorter buffers if output fits
    }
    let pos: usize = 0;
    let i: usize = 0;
    while (i < 4) {
        if (i > 0) {
            if (pos >= dst.len) { return error.BufferTooSmall; }
            dst[pos] = '.';
            pos += 1;
        }
        const prev = pos;
        pos = fmtU64Into(dst, pos, octets[i] as u64);
        if (pos == prev) { return error.BufferTooSmall; }
        i += 1;
    }
    return dst[0..pos];
}

/// Parse an IPv6 address string (full RFC 4291 / RFC 5952 syntax including `::` compression and IPv4-embedded tail).
pub fn parseIpv6Bytes(text: []const u8): ProtoErr![16]u8 {
    if (text.len < 2) {
        return error.InvalidIpAddr;
    }
    let head: [8]u16 = [0; 8];
    let head_len: usize = 0;
    let tail: [8]u16 = [0; 8];
    let tail_len: usize = 0;
    let seen_double_colon = false;

    let i: usize = 0;
    if (text[0] == ':') {
        if (text.len < 2 || text[1] != ':') {
            return error.InvalidIpAddr;
        }
        seen_double_colon = true;
        i = 2;
    }

    while (i < text.len) {
        // Check if remainder is an embedded IPv4 address (contains '.')
        let has_dot = false;
        let scan = i;
        while (scan < text.len && text[scan] != ':') {
            if (text[scan] == '.') {
                has_dot = true;
            }
            scan += 1;
        }
        if (has_dot) {
            const v4 = parseIpv4Bytes(text[i..text.len])?;
            const hi: u16 = ((v4[0] as u16) << 8) | (v4[1] as u16);
            const lo: u16 = ((v4[2] as u16) << 8) | (v4[3] as u16);
            if (!seen_double_colon) {
                if (head_len + 2 > 8) { return error.InvalidIpAddr; }
                head[head_len] = hi;
                head[head_len + 1] = lo;
                head_len += 2;
            } else {
                if (tail_len + 2 > 8) { return error.InvalidIpAddr; }
                tail[tail_len] = hi;
                tail[tail_len + 1] = lo;
                tail_len += 2;
            }
            i = text.len;
            break;
        }

        // Parse 1..4 hex digits
        let val: u32 = 0;
        let digits: usize = 0;
        while (i < text.len && text[i] != ':') {
            const nib = hexNibble(text[i]) ?? return error.InvalidIpAddr;
            val = (val << 4) | (nib as u32);
            digits += 1;
            if (digits > 4) { return error.InvalidIpAddr; }
            i += 1;
        }
        if (digits == 0) {
            return error.InvalidIpAddr;
        }
        if (!seen_double_colon) {
            if (head_len >= 8) { return error.InvalidIpAddr; }
            head[head_len] = val as u16;
            head_len += 1;
        } else {
            if (tail_len >= 8) { return error.InvalidIpAddr; }
            tail[tail_len] = val as u16;
            tail_len += 1;
        }

        if (i < text.len) {
            // Must be ':'
            i += 1;
            if (i >= text.len) {
                return error.InvalidIpAddr;
            }
            if (text[i] == ':') {
                if (seen_double_colon) {
                    return error.InvalidIpAddr;
                }
                seen_double_colon = true;
                i += 1;
                if (i == text.len) {
                    break;
                }
            }
        }
    }

    let segs: [8]u16 = [0; 8];
    if (!seen_double_colon) {
        if (head_len != 8) {
            return error.InvalidIpAddr;
        }
        let k: usize = 0;
        while (k < 8) {
            segs[k] = head[k];
            k += 1;
        }
    } else {
        if (head_len + tail_len >= 8) {
            return error.InvalidIpAddr;
        }
        let k: usize = 0;
        while (k < head_len) {
            segs[k] = head[k];
            k += 1;
        }
        const zero_count = 8 - head_len - tail_len;
        k = 0;
        while (k < tail_len) {
            segs[head_len + zero_count + k] = tail[k];
            k += 1;
        }
    }

    let out: [16]u8 = [0; 16];
    let s_idx: usize = 0;
    while (s_idx < 8) {
        out[s_idx * 2] = ((segs[s_idx] >> 8) & 0xFF) as u8;
        out[s_idx * 2 + 1] = (segs[s_idx] & 0xFF) as u8;
        s_idx += 1;
    }
    return out;
}

/// Format a 16-byte IPv6 address in RFC 5952 canonical form into `dst`.
pub fn formatIpv6BytesInto(dst: []u8, octets: [16]u8): ProtoErr![]const u8 {
    let segs: [8]u16 = [0; 8];
    let i: usize = 0;
    while (i < 8) {
        segs[i] = ((octets[i * 2] as u16) << 8) | (octets[i * 2 + 1] as u16);
        i += 1;
    }

    // Find longest run of consecutive zero segments (length >= 2 per RFC 5952 §4.2.2)
    let best_start: usize = 8;
    let best_len: usize = 0;
    let cur_start: usize = 0;
    let cur_len: usize = 0;
    i = 0;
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

    let pos: usize = 0;
    i = 0;
    while (i < 8) {
        if (i == best_start) {
            if (pos + 2 > dst.len) { return error.BufferTooSmall; }
            dst[pos] = ':';
            dst[pos + 1] = ':';
            pos += 2;
            i += best_len;
            continue;
        }
        if (i > 0 && i != best_start + best_len) {
            if (pos >= dst.len) { return error.BufferTooSmall; }
            dst[pos] = ':';
            pos += 1;
        }
        pos = fmtU16HexLowerInto(dst, pos, segs[i]);
        i += 1;
    }
    return dst[0..pos];
}

// ============================================================================
// A (RFC 1035 §3.4.1) — IPv4 Address Record
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct A {
    octets: [4]u8 = [0, 0, 0, 0];

    pub static fn init(a: u8, b: u8, c: u8, d: u8): A {
        return A { octets: [a, b, c, d] };
    }

    pub static fn fromOctets(octets: [4]u8): A {
        return A { octets: octets };
    }

    pub static fn fromIpv4(addr: Ipv4Addr): A {
        return A { octets: addr.octets };
    }

    pub static fn parse(text: []const u8): ProtoErr!A {
        const octets = parseIpv4Bytes(text)?;
        return A { octets: octets };
    }

    pub fn toIpv4(): Ipv4Addr {
        return Ipv4Addr.init(_.octets[0], _.octets[1], _.octets[2], _.octets[3]);
    }

    pub fn asOctets(): [4]u8 {
        return _.octets;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emitVec(_.octets[0..4]);
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!A {
        const octets = decoder.readIpv4()?;
        return A { octets: octets };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        return formatIpv4BytesInto(dst, _.octets);
    }

    pub fn equals(other: A): bool {
        return bytesEq(_.octets[0..4], other.octets[0..4]);
    }

    pub fn cmp(other: A): i32 {
        return compareWireBytes(_.octets[0..4], other.octets[0..4]);
    }
}

// ============================================================================
// AAAA (RFC 3596 §2.2) — IPv6 Address Record
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AAAA {
    octets: [16]u8 = [0; 16];

    pub static fn fromOctets(octets: [16]u8): AAAA {
        return AAAA { octets: octets };
    }

    pub static fn fromSegments(segs: [8]u16): AAAA {
        let octets: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 8) {
            octets[i * 2] = ((segs[i] >> 8) & 0xFF) as u8;
            octets[i * 2 + 1] = (segs[i] & 0xFF) as u8;
            i += 1;
        }
        return AAAA { octets: octets };
    }

    pub static fn fromIpv6(addr: Ipv6Addr): AAAA {
        return AAAA.fromSegments(addr.segments);
    }

    pub static fn parse(text: []const u8): ProtoErr!AAAA {
        const octets = parseIpv6Bytes(text)?;
        return AAAA { octets: octets };
    }

    pub fn toSegments(): [8]u16 {
        let segs: [8]u16 = [0; 8];
        let i: usize = 0;
        while (i < 8) {
            segs[i] = ((_.octets[i * 2] as u16) << 8) | (_.octets[i * 2 + 1] as u16);
            i += 1;
        }
        return segs;
    }

    pub fn toIpv6(): Ipv6Addr {
        return Ipv6Addr { segments: _.toSegments() };
    }

    pub fn asOctets(): [16]u8 {
        return _.octets;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emitVec(_.octets[0..16]);
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!AAAA {
        const octets = decoder.readIpv6()?;
        return AAAA { octets: octets };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        return formatIpv6BytesInto(dst, _.octets);
    }

    pub fn equals(other: AAAA): bool {
        return bytesEq(_.octets[0..16], other.octets[0..16]);
    }

    pub fn cmp(other: AAAA): i32 {
        return compareWireBytes(_.octets[0..16], other.octets[0..16]);
    }
}

// ============================================================================
// Name-based RDATA records: ANAME, CNAME, NS, PTR
// ============================================================================

@[Copy, Clone, Debug]
pub struct ANAME {
    name: Name = Name.root();

    pub static fn init(name: Name): ANAME { return ANAME { name: name }; }
    pub fn getName(): Name { return _.name; }
    pub fn emit(encoder: *BinEncoder): ProtoErr!void { return _.name.emitAsCanonical(encoder, encoder.isCanonicalNames()); }
    pub static fn read(decoder: *BinDecoder): ProtoErr!ANAME { return ANAME { name: Name.read(decoder)? }; }
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 { return _.name.formatInto(dst); }
    pub fn equals(other: ANAME): bool { return _.name.eqIgnoreCase(other.name); }
    pub fn cmp(other: ANAME): i32 { return _.name.cmpCanonical(other.name); }
}

@[Copy, Clone, Debug]
pub struct CNAME {
    name: Name = Name.root();

    pub static fn init(name: Name): CNAME { return CNAME { name: name }; }
    pub fn getName(): Name { return _.name; }
    pub fn emit(encoder: *BinEncoder): ProtoErr!void { return _.name.emit(encoder); }
    pub static fn read(decoder: *BinDecoder): ProtoErr!CNAME { return CNAME { name: Name.read(decoder)? }; }
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 { return _.name.formatInto(dst); }
    pub fn equals(other: CNAME): bool { return _.name.eqIgnoreCase(other.name); }
    pub fn cmp(other: CNAME): i32 { return _.name.cmpCanonical(other.name); }
}

@[Copy, Clone, Debug]
pub struct NS {
    name: Name = Name.root();

    pub static fn init(name: Name): NS { return NS { name: name }; }
    pub fn getName(): Name { return _.name; }
    pub fn emit(encoder: *BinEncoder): ProtoErr!void { return _.name.emit(encoder); }
    pub static fn read(decoder: *BinDecoder): ProtoErr!NS { return NS { name: Name.read(decoder)? }; }
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 { return _.name.formatInto(dst); }
    pub fn equals(other: NS): bool { return _.name.eqIgnoreCase(other.name); }
    pub fn cmp(other: NS): i32 { return _.name.cmpCanonical(other.name); }
}

@[Copy, Clone, Debug]
pub struct PTR {
    name: Name = Name.root();

    pub static fn init(name: Name): PTR { return PTR { name: name }; }
    pub fn getName(): Name { return _.name; }
    pub fn emit(encoder: *BinEncoder): ProtoErr!void { return _.name.emit(encoder); }
    pub static fn read(decoder: *BinDecoder): ProtoErr!PTR { return PTR { name: Name.read(decoder)? }; }
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 { return _.name.formatInto(dst); }
    pub fn equals(other: PTR): bool { return _.name.eqIgnoreCase(other.name); }
    pub fn cmp(other: PTR): i32 { return _.name.cmpCanonical(other.name); }
}

// ============================================================================
// MX (RFC 1035 §3.3.9) — Mail Exchange Record
// ============================================================================

@[Copy, Clone, Debug]
pub struct MX {
    preference: u16 = 0;
    exchange: Name = Name.root();

    pub static fn init(preference: u16, exchange: Name): MX {
        return MX {
            preference: preference,
            exchange: exchange,
        };
    }

    pub fn getPreference(): u16 { return _.preference; }
    pub fn getExchange(): Name { return _.exchange; }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.preference)?;
        return _.exchange.emit(encoder);
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!MX {
        const pref = (decoder.readU16()?).unverified();
        const exchange = Name.read(decoder)?;
        return MX.init(pref, exchange);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.preference as u64);
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        const name_str = _.exchange.formatInto(dst[pos..dst.len])?;
        pos += name_str.len;
        return dst[0..pos];
    }

    pub fn equals(other: MX): bool {
        return _.preference == other.preference && _.exchange.eqIgnoreCase(other.exchange);
    }

    pub fn cmp(other: MX): i32 {
        if (_.preference < other.preference) { return -1; }
        if (_.preference > other.preference) { return 1; }
        return _.exchange.cmpCanonical(other.exchange);
    }
}

// ============================================================================
// SOA (RFC 1035 §3.3.13) — Start of Authority Record
// ============================================================================

@[Copy, Clone, Debug]
pub struct SOA {
    mname: Name = Name.root();
    rname: Name = Name.root();
    serial: u32 = 0;
    refresh: i32 = 0;
    retry: i32 = 0;
    expire: i32 = 0;
    minimum: u32 = 0;

    pub static fn init(
        mname: Name,
        rname: Name,
        serial: u32,
        refresh: i32,
        retry: i32,
        expire: i32,
        minimum: u32,
    ): SOA {
        return SOA {
            mname: mname,
            rname: rname,
            serial: serial,
            refresh: refresh,
            retry: retry,
            expire: expire,
            minimum: minimum,
        };
    }

    pub fn getMname(): Name { return _.mname; }
    pub fn getRname(): Name { return _.rname; }
    pub fn getSerial(): u32 { return _.serial; }
    pub fn getRefresh(): i32 { return _.refresh; }
    pub fn getRetry(): i32 { return _.retry; }
    pub fn getExpire(): i32 { return _.expire; }
    pub fn getMinimum(): u32 { return _.minimum; }

    pub fn incrementSerial(*_) {
        _.serial = _.serial +% 1;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        _.mname.emit(encoder)?;
        _.rname.emit(encoder)?;
        encoder.emitU32(_.serial)?;
        encoder.emitI32(_.refresh)?;
        encoder.emitI32(_.retry)?;
        encoder.emitI32(_.expire)?;
        return encoder.emitU32(_.minimum);
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!SOA {
        const mname = Name.read(decoder)?;
        const rname = Name.read(decoder)?;
        const serial = (decoder.readU32()?).unverified();
        const refresh = decoder.readI32()?;
        const retry = decoder.readI32()?;
        const expire = decoder.readI32()?;
        const minimum = (decoder.readU32()?).unverified();
        return SOA.init(mname, rname, serial, refresh, retry, expire, minimum);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        const m_str = _.mname.formatInto(dst[pos..dst.len])?;
        pos += m_str.len;
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        const r_str = _.rname.formatInto(dst[pos..dst.len])?;
        pos += r_str.len;
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        pos = fmtU64Into(dst, pos, _.serial as u64);
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        pos = fmtI32Into(dst, pos, _.refresh);
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        pos = fmtI32Into(dst, pos, _.retry);
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        pos = fmtI32Into(dst, pos, _.expire);
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        pos = fmtU64Into(dst, pos, _.minimum as u64);
        return dst[0..pos];
    }

    pub fn equals(other: SOA): bool {
        return _.serial == other.serial
            && _.refresh == other.refresh
            && _.retry == other.retry
            && _.expire == other.expire
            && _.minimum == other.minimum
            && _.mname.eqIgnoreCase(other.mname)
            && _.rname.eqIgnoreCase(other.rname);
    }

    pub fn cmp(other: SOA): i32 {
        const mc = _.mname.cmpCanonical(other.mname);
        if (mc != 0) { return mc; }
        const rc = _.rname.cmpCanonical(other.rname);
        if (rc != 0) { return rc; }
        if (_.serial < other.serial) { return -1; }
        if (_.serial > other.serial) { return 1; }
        if (_.refresh < other.refresh) { return -1; }
        if (_.refresh > other.refresh) { return 1; }
        if (_.retry < other.retry) { return -1; }
        if (_.retry > other.retry) { return 1; }
        if (_.expire < other.expire) { return -1; }
        if (_.expire > other.expire) { return 1; }
        if (_.minimum < other.minimum) { return -1; }
        if (_.minimum > other.minimum) { return 1; }
        return 0;
    }
}

// ============================================================================
// SRV (RFC 2782) — Service Locator Record
// ============================================================================

@[Copy, Clone, Debug]
pub struct SRV {
    priority: u16 = 0;
    weight: u16 = 0;
    port: u16 = 0;
    target: Name = Name.root();

    pub static fn init(priority: u16, weight: u16, port: u16, target: Name): SRV {
        return SRV {
            priority: priority,
            weight: weight,
            port: port,
            target: target,
        };
    }

    pub fn getPriority(): u16 { return _.priority; }
    pub fn getWeight(): u16 { return _.weight; }
    pub fn getPort(): u16 { return _.port; }
    pub fn getTarget(): Name { return _.target; }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.priority)?;
        encoder.emitU16(_.weight)?;
        encoder.emitU16(_.port)?;
        // RFC 2782: Target name MUST NOT be compressed.
        return _.target.emitAsCanonical(encoder, true);
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!SRV {
        const priority = (decoder.readU16()?).unverified();
        const weight = (decoder.readU16()?).unverified();
        const port = (decoder.readU16()?).unverified();
        const target = Name.read(decoder)?;
        return SRV.init(priority, weight, port, target);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtU64Into(dst, 0, _.priority as u64);
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        pos = fmtU64Into(dst, pos, _.weight as u64);
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        pos = fmtU64Into(dst, pos, _.port as u64);
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        const target_str = _.target.formatInto(dst[pos..dst.len])?;
        pos += target_str.len;
        return dst[0..pos];
    }

    pub fn equals(other: SRV): bool {
        return _.priority == other.priority
            && _.weight == other.weight
            && _.port == other.port
            && _.target.eqIgnoreCase(other.target);
    }

    pub fn cmp(other: SRV): i32 {
        if (_.priority < other.priority) { return -1; }
        if (_.priority > other.priority) { return 1; }
        if (_.weight < other.weight) { return -1; }
        if (_.weight > other.weight) { return 1; }
        if (_.port < other.port) { return -1; }
        if (_.port > other.port) { return 1; }
        return _.target.cmpCanonical(other.target);
    }
}

// ============================================================================
// TXT (RFC 1035 §3.3.14) — Text Strings Record
// ============================================================================

/// DNS TXT record storing one or more `<character-string>` segments (each <= 255 bytes).
pub struct TXT {
    txt_data: ManagedVec<[]u8>? = null;

    pub static fn empty(): TXT {
        return TXT {};
    }

    /// Create a TXT record from a slice of strings (automatically splitting strings > 255 bytes into 255-byte chunks).
    pub static fn fromStrings(alloc: std.mem.Allocator, strings: []const []const u8): ProtoErr!TXT {
        let txt = TXT.empty();
        errdefer txt.deinit(alloc);
        let i: usize = 0;
        while (i < strings.len) {
            txt.pushAutoSplit(alloc, strings[i])?;
            i += 1;
        }
        return txt;
    }

    /// Create a TXT record from a single byte slice (auto-split into <= 255-byte character strings).
    pub static fn fromBytes(alloc: std.mem.Allocator, data: []const u8): ProtoErr!TXT {
        let txt = TXT.empty();
        errdefer txt.deinit(alloc);
        txt.pushAutoSplit(alloc, data)?;
        return txt;
    }

    pub fn pushSegment(*_, alloc: std.mem.Allocator, seg: []const u8): ProtoErr!void {
        if (seg.len > 255) {
            return error.CharacterDataTooLong;
        }
        const owned = dupeBytes(alloc, seg)?;
        if (_.txt_data == null) {
            _.txt_data = ManagedVec<[]u8>.init(alloc);
        }
        _.txt_data.?.push(owned) catch {
            unsafe { alloc.free(owned); }
            return error.OutOfMemory;
        };
    }

    pub fn pushAutoSplit(*_, alloc: std.mem.Allocator, data: []const u8): ProtoErr!void {
        if (data.len == 0) {
            return _.pushSegment(alloc, "");
        }
        let off: usize = 0;
        while (off < data.len) {
            const rem = data.len - off;
            const chunk = if (rem > 255) (255 as usize) else rem;
            _.pushSegment(alloc, data[off..(off + chunk)])?;
            off += chunk;
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.txt_data != null) {
            let i: usize = 0;
            while (i < _.txt_data.?.items.len) {
                unsafe { alloc.free(_.txt_data.?.items[i]); }
                i += 1;
            }
            _.txt_data.?.deinit();
            _.txt_data = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!TXT {
        let copy = TXT.empty();
        errdefer copy.deinit(alloc);
        if (_.txt_data != null) {
            let i: usize = 0;
            while (i < _.txt_data.?.items.len) {
                copy.pushSegment(alloc, _.txt_data.?.items[i])?;
                i += 1;
            }
        }
        return copy;
    }

    pub fn segmentCount(): usize {
        if (_.txt_data == null) { return 0; }
        return _.txt_data.?.items.len;
    }

    pub fn segmentAt(idx: usize): ([]const u8)? {
        if (_.txt_data == null || idx >= _.txt_data.?.items.len) {
            return null;
        }
        return _.txt_data.?.items[idx];
    }

    /// Concatenate all segments into an owned byte buffer.
    pub fn concatAlloc(alloc: std.mem.Allocator): ProtoErr![]u8 {
        let total: usize = 0;
        if (_.txt_data != null) {
            let i: usize = 0;
            while (i < _.txt_data.?.items.len) {
                total += _.txt_data.?.items[i].len;
                i += 1;
            }
        }
        let out = unsafe { alloc.alloc(u8, total) } catch return error.OutOfMemory;
        let pos: usize = 0;
        if (_.txt_data != null) {
            let i: usize = 0;
            while (i < _.txt_data.?.items.len) {
                const seg = _.txt_data.?.items[i];
                let j: usize = 0;
                while (j < seg.len) {
                    out[pos] = seg[j];
                    pos += 1;
                    j += 1;
                }
                i += 1;
            }
        }
        return out;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        if (_.txt_data == null || _.txt_data.?.items.len == 0) {
            return encoder.emit(0);
        }
        let i: usize = 0;
        while (i < _.txt_data.?.items.len) {
            encoder.emitCharacterData(_.txt_data.?.items[i])?;
            i += 1;
        }
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!TXT {
        let txt = TXT.empty();
        errdefer txt.deinit(alloc);
        const start = decoder.getIndex();
        const end = start + rdata_len;
        if (end > decoder.len()) {
            return error.NotEnoughBytes;
        }
        while (decoder.getIndex() < end) {
            const seg = (decoder.readCharacterData()?).unverified();
            if (decoder.getIndex() > end) {
                return error.IncorrectRDataLengthRead;
            }
            txt.pushSegment(alloc, seg)?;
        }
        return txt;
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        if (_.txt_data != null) {
            let i: usize = 0;
            while (i < _.txt_data.?.items.len) {
                if (i > 0) {
                    if (pos >= dst.len) { return error.BufferTooSmall; }
                    dst[pos] = ' ';
                    pos += 1;
                }
                pos = formatCharStringInto(dst, pos, _.txt_data.?.items[i])?;
                i += 1;
            }
        }
        return dst[0..pos];
    }

    pub fn equals(other: TXT): bool {
        const a_len = _.segmentCount();
        const b_len = other.segmentCount();
        if (a_len != b_len) {
            return false;
        }
        let i: usize = 0;
        while (i < a_len) {
            if (!bytesEq(_.txt_data.?.items[i], other.txt_data.?.items[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    pub fn cmp(other: TXT): i32 {
        const a_len = _.segmentCount();
        const b_len = other.segmentCount();
        const min_n = if (a_len < b_len) a_len else b_len;
        let i: usize = 0;
        while (i < min_n) {
            const a = _.txt_data.?.items[i];
            const b = other.txt_data.?.items[i];
            if (a.len < b.len) { return -1; }
            if (a.len > b.len) { return 1; }
            const c = compareWireBytes(a, b);
            if (c != 0) { return c; }
            i += 1;
        }
        if (a_len < b_len) { return -1; }
        if (a_len > b_len) { return 1; }
        return 0;
    }
}

// ============================================================================
// NULL (RFC 1035 §3.3.10) — Arbitrary Binary Payload Record
// ============================================================================

pub struct NULL {
    anything: []u8 = "";
    owned: bool = false;

    pub static fn empty(): NULL {
        return NULL {};
    }

    pub static fn init(alloc: std.mem.Allocator, data: []const u8): ProtoErr!NULL {
        if (data.len == 0) {
            return NULL.empty();
        }
        const copy = dupeBytes(alloc, data)?;
        return NULL { anything: copy, owned: true };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.anything.len > 0) {
            unsafe { alloc.free(_.anything); }
        }
        _.anything = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!NULL {
        return NULL.init(alloc, _.anything);
    }

    pub fn asBytes(): []const u8 {
        return _.anything;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emitVec(_.anything);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!NULL {
        if (rdata_len == 0) {
            return NULL.empty();
        }
        const bytes = decoder.readVec(alloc, rdata_len)?;
        return NULL { anything: bytes, owned: true };
    }

    /// Format in RFC 3597 generic format `\# <len> <hex>`.
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = fmtStrInto(dst, 0, "\\# ");
        pos = fmtU64Into(dst, pos, _.anything.len as u64);
        if (_.anything.len > 0) {
            if (pos >= dst.len) { return error.BufferTooSmall; }
            dst[pos] = ' ';
            pos += 1;
            const hex = encodeHexUpperInto(dst[pos..dst.len], _.anything)?;
            pos += hex.len;
        }
        return dst[0..pos];
    }

    pub fn equals(other: NULL): bool {
        return bytesEq(_.anything, other.anything);
    }

    pub fn cmp(other: NULL): i32 {
        return compareWireBytes(_.anything, other.anything);
    }
}

// ============================================================================
// HINFO (RFC 1035 §3.3.2) — Host Information Record
// ============================================================================

pub struct HINFO {
    cpu: []u8 = "";
    os: []u8 = "";
    owned: bool = false;

    pub static fn init(alloc: std.mem.Allocator, cpu: []const u8, os: []const u8): ProtoErr!HINFO {
        if (cpu.len > 255 || os.len > 255) {
            return error.CharacterDataTooLong;
        }
        const c = dupeBytes(alloc, cpu)?;
        const o = dupeBytes(alloc, os) catch {
            unsafe { alloc.free(c); }
            return error.OutOfMemory;
        };
        return HINFO { cpu: c, os: o, owned: true };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if (_.cpu.len > 0) { unsafe { alloc.free(_.cpu); } }
            if (_.os.len > 0) { unsafe { alloc.free(_.os); } }
        }
        _.cpu = "";
        _.os = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!HINFO {
        return HINFO.init(alloc, _.cpu, _.os);
    }

    pub fn getCpu(): []const u8 { return _.cpu; }
    pub fn getOs(): []const u8 { return _.os; }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitCharacterData(_.cpu)?;
        return encoder.emitCharacterData(_.os);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!HINFO {
        const start = decoder.getIndex();
        const cpu_slice = (decoder.readCharacterData()?).unverified();
        const os_slice = (decoder.readCharacterData()?).unverified();
        decoder.verifyConsumed(start, rdata_len)?;
        return HINFO.init(alloc, cpu_slice, os_slice);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        let pos = formatCharStringInto(dst, 0, _.cpu)?;
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = ' ';
        pos += 1;
        pos = formatCharStringInto(dst, pos, _.os)?;
        return dst[0..pos];
    }

    pub fn equals(other: HINFO): bool {
        return bytesEq(_.cpu, other.cpu) && bytesEq(_.os, other.os);
    }

    pub fn cmp(other: HINFO): i32 {
        const c = compareWireBytes(_.cpu, other.cpu);
        if (c != 0) { return c; }
        return compareWireBytes(_.os, other.os);
    }
}

// ============================================================================
// OPENPGPKEY (RFC 7929) — OpenPGP Public Key Transferable Key Record
// ============================================================================

pub struct OPENPGPKEY {
    public_key: []u8 = "";
    owned: bool = false;

    pub static fn init(alloc: std.mem.Allocator, key_bytes: []const u8): ProtoErr!OPENPGPKEY {
        if (key_bytes.len == 0) {
            return OPENPGPKEY {};
        }
        const copy = dupeBytes(alloc, key_bytes)?;
        return OPENPGPKEY { public_key: copy, owned: true };
    }

    pub static fn fromBase64(alloc: std.mem.Allocator, b64: []const u8): ProtoErr!OPENPGPKEY {
        const decoded = decodeAlloc(alloc, b64, Base64Variant.Standard) catch return error.InvalidBase64;
        return OPENPGPKEY { public_key: decoded, owned: true };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.public_key.len > 0) {
            unsafe { alloc.free(_.public_key); }
        }
        _.public_key = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!OPENPGPKEY {
        return OPENPGPKEY.init(alloc, _.public_key);
    }

    pub fn asBytes(): []const u8 {
        return _.public_key;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emitVec(_.public_key);
    }

    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder, rdata_len: usize): ProtoErr!OPENPGPKEY {
        if (rdata_len == 0) {
            return OPENPGPKEY {};
        }
        const bytes = decoder.readVec(alloc, rdata_len)?;
        return OPENPGPKEY { public_key: bytes, owned: true };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        const out = encodeToSlice(dst, _.public_key, Base64Variant.Standard) catch return error.BufferTooSmall;
        return out;
    }

    pub fn equals(other: OPENPGPKEY): bool {
        return bytesEq(_.public_key, other.public_key);
    }

    pub fn cmp(other: OPENPGPKEY): i32 {
        return compareWireBytes(_.public_key, other.public_key);
    }
}

// ============================================================================
// IPv4 / IPv6 Classification, MX / SRV Selection, SOA Timers & DNS-SD TXT Helpers
// ============================================================================

/// Returns true if an `A` record address is in RFC 1918 private space (`10/8`, `172.16/12`, `192.168/16`).
pub fn ipv4IsPrivate(a: A): bool {
    const o = a.octets;
    if (o[0] == 10) { return true; }
    if (o[0] == 172 && o[1] >= 16 && o[1] <= 31) { return true; }
    if (o[0] == 192 && o[1] == 168) { return true; }
    return false;
}

/// Returns true if an `A` record address is loopback (`127.0.0.0/8`).
pub fn ipv4IsLoopback(a: A): bool { return a.octets[0] == 127; }

/// Returns true if an `A` record address is link-local (`169.254.0.0/16`).
pub fn ipv4IsLinkLocal(a: A): bool { return a.octets[0] == 169 && a.octets[1] == 254; }

/// Returns true if an `A` record address is multicast (`224.0.0.0/4`).
pub fn ipv4IsMulticast(a: A): bool { return (a.octets[0] & 0xF0) == 224; }

/// Returns true if an `A` record address is RFC 5737 documentation space (`192.0.2/24`, `198.51.100/24`, `203.0.113/24`).
pub fn ipv4IsDocumentation(a: A): bool {
    const o = a.octets;
    if (o[0] == 192 && o[1] == 0 && o[2] == 2) { return true; }
    if (o[0] == 198 && o[1] == 51 && o[2] == 100) { return true; }
    if (o[0] == 203 && o[1] == 0 && o[2] == 113) { return true; }
    return false;
}

/// Returns true if an `AAAA` record address is RFC 4193 Unique Local (`fc00::/7`).
pub fn ipv6IsUniqueLocal(a: AAAA): bool { return (a.octets[0] & 0xFE) == 0xFC; }

/// Returns true if an `AAAA` record address is link-local unicast (`fe80::/10`).
pub fn ipv6IsLinkLocal(a: AAAA): bool { return a.octets[0] == 0xFE && (a.octets[1] & 0xC0) == 0x80; }

/// Returns true if an `AAAA` record address is multicast (`ff00::/8`).
pub fn ipv6IsMulticast(a: AAAA): bool { return a.octets[0] == 0xFF; }

/// Returns true if an `AAAA` record address is RFC 3849 documentation (`2001:db8::/32`).
pub fn ipv6IsDocumentation(a: AAAA): bool {
    return a.octets[0] == 0x20 && a.octets[1] == 0x01 && a.octets[2] == 0x0D && a.octets[3] == 0xB8;
}

/// RFC 7505 Null MX check (`preference == 0` and `exchange == "."`, indicating domain accepts no mail).
pub fn mxIsNullMx(mx: MX): bool {
    return mx.preference == 0 && mx.exchange.isRoot();
}

/// Sort a mutable slice of `MX` records in ascending preference order (RFC 5321 §5.1).
pub fn sortMxByPreference(records: []MX) {
    let i: usize = 1;
    while (i < records.len) {
        let j = i;
        while (j > 0 && records[j - 1].preference > records[j].preference) {
            const tmp = records[j - 1];
            records[j - 1] = records[j];
            records[j] = tmp;
            j -= 1;
        }
        i += 1;
    }
}

/// Sort a mutable slice of `SRV` records by RFC 2782 priority (ascending) then weight (descending).
pub fn sortSrvRecords(records: []SRV) {
    let i: usize = 1;
    while (i < records.len) {
        let j = i;
        while (j > 0) {
            const a = records[j - 1];
            const b = records[j];
            const should_swap = (a.priority > b.priority)
                || (a.priority == b.priority && a.weight < b.weight);
            if (!should_swap) { break; }
            records[j - 1] = b;
            records[j] = a;
            j -= 1;
        }
        i += 1;
    }
}

/// Select an `SRV` record from the lowest-priority tier using RFC 2782 weighted selection with caller-supplied `rand_u32`.
pub fn selectSrvWeighted(records: []const SRV, rand_u32: u32): SRV? {
    if (records.len == 0) { return null; }
    let min_prio = records[0].priority;
    let i: usize = 1;
    while (i < records.len) {
        if (records[i].priority < min_prio) { min_prio = records[i].priority; }
        i += 1;
    }

    let total_weight: u64 = 0;
    let first_match: usize = 0;
    let found = false;
    i = 0;
    while (i < records.len) {
        if (records[i].priority == min_prio && !records[i].target.isRoot()) {
            if (!found) {
                first_match = i;
                found = true;
            }
            total_weight += records[i].weight as u64;
        }
        i += 1;
    }
    if (!found) { return null; }
    if (total_weight == 0) { return records[first_match]; }

    const pick = (rand_u32 as u64) % total_weight;
    let acc: u64 = 0;
    i = 0;
    while (i < records.len) {
        if (records[i].priority == min_prio && !records[i].target.isRoot()) {
            acc += records[i].weight as u64;
            if (pick < acc) {
                return records[i];
            }
        }
        i += 1;
    }
    return records[first_match];
}

/// RFC 2308 §5 negative caching TTL: `min(soa_rr_ttl, soa.minimum)`.
pub fn soaNegativeCacheTtl(soa: SOA, rr_ttl: u32): u32 {
    return if (rr_ttl < soa.minimum) rr_ttl else soa.minimum;
}

/// Validate RFC 1912 / RFC 1035 SOA timer sanity (`refresh > retry`, `expire > refresh`).
pub fn soaTimersAreSane(soa: SOA): bool {
    return soa.refresh > 0 && soa.retry > 0 && soa.expire > 0
        && soa.refresh > soa.retry
        && soa.expire > soa.refresh;
}

/// RFC 6763 §6 DNS-SD TXT key/value attribute view.
@[Copy, Clone, Debug]
pub struct DnsSdAttr {
    key: []const u8 = "";
    value: ([]const u8)? = null;

    pub static fn parseSegment(seg: []const u8): DnsSdAttr? {
        if (seg.len == 0) { return null; }
        let i: usize = 0;
        while (i < seg.len) {
            if (seg[i] == '=') {
                if (i == 0) { return null; }
                return DnsSdAttr {
                    key: seg[0..i],
                    value: seg[(i + 1)..seg.len],
                };
            }
            i += 1;
        }
        return DnsSdAttr { key: seg, value: null };
    }

    pub fn isBooleanFlag(): bool { return _.value == null; }
}

/// Look up a DNS-SD TXT attribute value by key (case-insensitive per RFC 6763 §6.4).
pub fn txtLookupDnsSdAttr(txt: *const TXT, target_key: []const u8): DnsSdAttr? {
    let i: usize = 0;
    while (i < txt.segmentCount()) {
        if (seg := txt.segmentAt(i)) {
            if (attr := DnsSdAttr.parseSegment(seg)) {
                if (attr.key.len == target_key.len) {
                    let matched = true;
                    let j: usize = 0;
                    while (j < target_key.len) {
                        let a = attr.key[j];
                        let b = target_key[j];
                        if (a >= 'A' && a <= 'Z') { a += 32; }
                        if (b >= 'A' && b <= 'Z') { b += 32; }
                        if (a != b) { matched = false; break; }
                        j += 1;
                    }
                    if (matched) { return attr; }
                }
            }
        }
        i += 1;
    }
    return null;
}
