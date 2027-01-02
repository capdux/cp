// Source: crates.io/trust-dns-proto@0.23.2 (RFC 9114 HTTP/3 DoH3 framing, draft-vixie-dnsext-dns0x20, Conditional Forwarder)
// DNS-over-HTTP/3 (DoH3) QUIC varint & frame codec, DNS 0x20 bit case-randomization anti-spoofing,
// EDNS0 option sanitizer, and Split-Horizon Conditional Forwarder routing table.

import { bytesEq } from "cap:bin";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { dupeBytes } from "./serialize_binary.cp";
import { Name, LowerName } from "./rr_domain.cp";
import { EdnsCode } from "./rr_rdata_ext.cp";
import {
    DNS_HEADER_LEN,
    TransactionIdGenerator,
    patchMessageId,
} from "./op_header.cp";
import { Query, Edns } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DnsAddr,
    Protocol,
    DnsRequest,
    DnsResponse,
} from "./xfer_request.cp";

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

/// HTTP/3 ALPN identifier for DNS-over-HTTP/3 (RFC 9114 §3.1).
pub const DOH3_ALPN_PROTOCOL: []const u8 = "h3";
/// Maximum RFC 9000 62-bit variable-length integer value (2^62 - 1).
pub const QUIC_VARINT_MAX: u64 = 4611686018427387903;

// ============================================================================
// RFC 9000 §16 QUIC / HTTP/3 Variable-Length Integer Codec
// ============================================================================

/// Decoded QUIC variable-length integer paired with bytes consumed.
@[Copy, Clone, Debug]
pub struct DecodedVarInt {
    value: u64 = 0;
    consumed: usize = 0;
}

/// Compute the encoded byte length (1, 2, 4, or 8) for a QUIC variable-length integer.
pub fn quicVarIntEncodedLen(val: u64): ProtoErr!usize {
    if (val <= 63) { return 1; }
    if (val <= 16383) { return 2; }
    if (val <= 1073741823) { return 4; }
    if (val <= QUIC_VARINT_MAX) { return 8; }
    return error.Overflow;
}

/// Encode `val` as an RFC 9000 §16 variable-length integer into `dst`. Returns bytes written.
pub fn encodeQuicVarIntInto(dst: []u8, val: u64): ProtoErr!usize {
    const need = quicVarIntEncodedLen(val)?;
    if (dst.len < need) {
        return error.BufferTooSmall;
    }
    if (need == 1) {
        dst[0] = (val & 0x3F) as u8;
        return 1;
    }
    if (need == 2) {
        dst[0] = (0x40 | ((val >> 8) & 0x3F)) as u8;
        dst[1] = (val & 0xFF) as u8;
        return 2;
    }
    if (need == 4) {
        dst[0] = (0x80 | ((val >> 24) & 0x3F)) as u8;
        dst[1] = ((val >> 16) & 0xFF) as u8;
        dst[2] = ((val >> 8) & 0xFF) as u8;
        dst[3] = (val & 0xFF) as u8;
        return 4;
    }
    dst[0] = (0xC0 | ((val >> 56) & 0x3F)) as u8;
    dst[1] = ((val >> 48) & 0xFF) as u8;
    dst[2] = ((val >> 40) & 0xFF) as u8;
    dst[3] = ((val >> 32) & 0xFF) as u8;
    dst[4] = ((val >> 24) & 0xFF) as u8;
    dst[5] = ((val >> 16) & 0xFF) as u8;
    dst[6] = ((val >> 8) & 0xFF) as u8;
    dst[7] = (val & 0xFF) as u8;
    return 8;
}

/// Decode an RFC 9000 §16 variable-length integer from `src`.
pub fn decodeQuicVarInt(src: []const u8): ProtoErr!DecodedVarInt {
    if (src.len == 0) {
        return error.NotEnoughBytes;
    }
    const prefix = src[0] >> 6;
    const len: usize = switch (prefix) {
        0 => 1,
        1 => 2,
        2 => 4,
        else => 8,
    };
    if (src.len < len) {
        return error.NotEnoughBytes;
    }
    let val: u64 = (src[0] & 0x3F) as u64;
    let i: usize = 1;
    while (i < len) {
        val = (val << 8) | (src[i] as u64);
        i += 1;
    }
    return DecodedVarInt {
        value: val,
        consumed: len,
    };
}

// ============================================================================
// RFC 9114 HTTP/3 DoH3 Framing (DATA / HEADERS / SETTINGS)
// ============================================================================

/// HTTP/3 frame types used in DNS-over-HTTP/3 (RFC 9114 §7.2).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum H3DoHFrameType: u64 {
    Data = 0x00,
    Headers = 0x01,
    CancelPush = 0x03,
    Settings = 0x04,
    PushPromise = 0x05,
    GoAway = 0x07,
    MaxPushId = 0x0D,

    pub static fn fromU64(v: u64): H3DoHFrameType? {
        return switch (v) {
            0x00 => H3DoHFrameType.Data,
            0x01 => H3DoHFrameType.Headers,
            0x03 => H3DoHFrameType.CancelPush,
            0x04 => H3DoHFrameType.Settings,
            0x05 => H3DoHFrameType.PushPromise,
            0x07 => H3DoHFrameType.GoAway,
            0x0D => H3DoHFrameType.MaxPushId,
            else => null,
        };
    }

    pub fn toU64(): u64 { return @intFromEnum(_); }
}

/// Decoded HTTP/3 frame slice view (`type` + `payload` + `total_consumed`).
@[Copy, Clone, Debug]
pub struct DecodedH3Frame {
    frame_type: H3DoHFrameType = H3DoHFrameType.Data;
    payload: []const u8 = "";
    consumed: usize = 0;
}

/// Encode an HTTP/3 frame (`varint(type) || varint(len) || payload`) into an owned byte slice.
pub fn encodeH3Frame(
    alloc: std.mem.Allocator,
    frame_type: H3DoHFrameType,
    payload: []const u8,
): ProtoErr![]u8 {
    let hdr_buf: [16]u8 = [0; 16];
    const t_len = encodeQuicVarIntInto(hdr_buf[0..8], frame_type.toU64())?;
    const l_len = encodeQuicVarIntInto(hdr_buf[t_len..16], payload.len as u64)?;
    const total = t_len + l_len + payload.len;
    let out = unsafe { alloc.alloc(u8, total) } catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < t_len + l_len) {
        out[i] = hdr_buf[i];
        i += 1;
    }
    i = 0;
    while (i < payload.len) {
        out[t_len + l_len + i] = payload[i];
        i += 1;
    }
    return out;
}

/// Decode a single HTTP/3 frame from `buf`. Returns `null` if incomplete.
pub fn decodeH3Frame(buf: []const u8): ProtoErr!(DecodedH3Frame?) {
    if (buf.len == 0) {
        return null;
    }
    const ft_dec = decodeQuicVarInt(buf) catch return null;
    const len_dec = decodeQuicVarInt(buf[ft_dec.consumed..buf.len]) catch return null;
    const hdr_total = ft_dec.consumed + len_dec.consumed;
    const payload_len = len_dec.value as usize;
    if (buf.len < hdr_total + payload_len) {
        return null;
    }
    const ft = H3DoHFrameType.fromU64(ft_dec.value) orelse return error.DecodeError;
    return DecodedH3Frame {
        frame_type: ft,
        payload: buf[hdr_total..(hdr_total + payload_len)],
        consumed: hdr_total + payload_len,
    };
}

/// Lightweight HTTP/3 DoH3 client stream encoder/decoder (RFC 9114 + RFC 8484).
pub struct H3DoHClient {
    remote_addr: DnsAddr;
    next_stream_id: u64 = 0;
    queries_encoded: u64 = 0;
    responses_decoded: u64 = 0;

    pub static fn init(remote_addr: DnsAddr): H3DoHClient {
        return H3DoHClient {
            remote_addr: remote_addr,
        };
    }

    pub fn nextStreamId(*_): u64 {
        const sid = _.next_stream_id;
        _.next_stream_id += 4;
        return sid;
    }

    /// Encode a `DnsRequest` as an HTTP/3 `HEADERS + DATA` frame pair with DnsMessage ID = 0.
    pub fn encodeQueryFrames(*_, alloc: std.mem.Allocator, request: *DnsRequest): ProtoErr![]u8 {
        request.prepareForSend(alloc);
        let wire = request.message.toBytes(alloc)?;
        defer { unsafe { alloc.free(wire); } }
        * = patchMessageId(wire, 0)?;

        const hdr_frame = encodeH3Frame(alloc, H3DoHFrameType.Headers, "POST /dns-query h3")?;
        defer { unsafe { alloc.free(hdr_frame); } }
        const data_frame = encodeH3Frame(alloc, H3DoHFrameType.Data, wire)?;
        defer { unsafe { alloc.free(data_frame); } }

        let out = unsafe { alloc.alloc(u8, hdr_frame.len + data_frame.len) } catch return error.OutOfMemory;
        let i: usize = 0;
        while (i < hdr_frame.len) {
            out[i] = hdr_frame[i];
            i += 1;
        }
        i = 0;
        while (i < data_frame.len) {
            out[hdr_frame.len + i] = data_frame[i];
            i += 1;
        }
        _.queries_encoded += 1;
        return out;
    }

    /// Decode an HTTP/3 `HEADERS + DATA` response stream into a `DnsResponse`, restoring `original_id`.
    pub fn decodeResponseFrames(
        *_,
        alloc: std.mem.Allocator,
        stream_bytes: []const u8,
        original_id: u16,
    ): ProtoErr!DnsResponse {
        let pos: usize = 0;
        let dns_body = OwnedBytes.init(alloc);

        while (pos < stream_bytes.len) {
            const f_opt = decodeH3Frame(stream_bytes[pos..stream_bytes.len])?;
            const frame = f_opt orelse return error.NotEnoughBytes;
            if (frame.frame_type == H3DoHFrameType.Data) {
                dns_body.appendSlice(frame.payload) catch return error.OutOfMemory;
            }
            pos += frame.consumed;
        }
        if (dns_body.items.len < DNS_HEADER_LEN) {
            return error.NotEnoughBytes;
        }
        let resp = DnsResponse.fromBuffer(alloc, dns_body.items, _.remote_addr, Protocol.Https)?;
        resp.messageMut().setId(original_id);
        _.responses_decoded += 1;
        return resp;
    }
}

// ============================================================================
// DNS 0x20 Bit Case-Randomization (draft-vixie-dnsext-dns0x20)
// ============================================================================

/// Anti-spoofing QNAME case-randomizer (XORs ASCII letters with 0x20 using PRNG bits)
/// and exact-case response echo verifier.
pub struct Query0x20Randomizer {
    prng: TransactionIdGenerator = TransactionIdGenerator.init(0xC6A4A7935BD1E995);

    pub static fn init(seed: u64): Query0x20Randomizer {
        return Query0x20Randomizer {
            prng: TransactionIdGenerator.init(seed),
        };
    }

    /// Produce a case-randomized `Name` equivalent to `original` (same labels, randomized letter case).
    pub fn randomizeName(*_, original: Name): ProtoErr!Name {
        let buf: [260]u8 = [0; 260];
        const ascii = original.formatInto(buf[0..260])?;
        let out: [260]u8 = [0; 260];
        let bits: u16 = _.prng.nextId();
        let bit_idx: u4 = 0;
        let i: usize = 0;
        while (i < ascii.len) {
            let c = ascii[i];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
                if (bit_idx == 15) {
                    bits = _.prng.nextId();
                    bit_idx = 0;
                }
                const flip = ((bits >> bit_idx) & 1) != 0;
                bit_idx += 1;
                if (flip) {
                    c = c ^ 0x20;
                }
            }
            out[i] = c;
            i += 1;
        }
        return Name.fromAscii(out[0..ascii.len]);
    }

    /// Verify that a DNS response's echoed QNAME preserves exact 0x20 bit casing from the randomized query.
    pub static fn verifyEchoedCase(sent_randomized: Name, response_msg: *const DnsMessage): bool {
        const resp_q = response_msg.firstQuery() orelse return false;
        return resp_q.getName().exactEquals(sent_randomized);
    }
}

// ============================================================================
// Conditional Forwarder & EDNS0 Option Sanitizer (Split-Horizon DNS Routing)
// ============================================================================

/// Forwarding target rule mapping a domain suffix to a specific upstream server & protocol.
@[Copy, Clone, Debug]
pub struct ForwarderRule {
    domain_suffix: Name;
    upstream_addr: DnsAddr;
    protocol: Protocol = Protocol.Udp;
    strip_client_subnet: bool = false;
    priority: u16 = 100;

    pub static fn init(domain_suffix: Name, upstream_addr: DnsAddr, protocol: Protocol): ForwarderRule {
        return ForwarderRule {
            domain_suffix: domain_suffix,
            upstream_addr: upstream_addr,
            protocol: protocol,
        };
    }
}

/// Split-horizon conditional DNS forwarder using longest-suffix domain matching.
pub struct ConditionalForwarder {
    rules: ManagedVec<ForwarderRule>? = null;
    default_upstream: DnsAddr = DnsAddr.initV4(1, 1, 1, 1, 53);
    default_protocol: Protocol = Protocol.Udp;

    pub static fn init(default_upstream: DnsAddr, default_protocol: Protocol): ConditionalForwarder {
        return ConditionalForwarder {
            default_upstream: default_upstream,
            default_protocol: default_protocol,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.rules != null) {
            _.rules.?.deinit();
            _.rules = null;
        }
    }

    pub fn addRule(*_, alloc: std.mem.Allocator, rule: ForwarderRule): ProtoErr!void {
        if (_.rules == null) {
            _.rules = ManagedVec<ForwarderRule>.init(alloc);
        }
        _.rules.?.push(rule) catch return error.OutOfMemory;
    }

    /// Resolve the best forwarding rule for `qname` (longest matching suffix, then lowest priority value).
    pub fn routeQuery(qname: Name): ForwarderRule {
        if (_.rules == null) {
            return ForwarderRule.init(Name.root(), _.default_upstream, _.default_protocol);
        }
        let best_idx: usize? = null;
        let best_labels: usize = 0;
        let best_prio: u16 = 65535;

        let i: usize = 0;
        while (i < _.rules.?.items.len) {
            const suf = _.rules.?.items[i].domain_suffix;
            if (suf.zoneOf(qname)) {
                const n = suf.numLabels();
                const pr = _.rules.?.items[i].priority;
                if (best_idx == null || n > best_labels || (n == best_labels && pr < best_prio)) {
                    best_idx = i;
                    best_labels = n;
                    best_prio = pr;
                }
            }
            i += 1;
        }

        if (idx := best_idx) {
            return _.rules.?.items[idx];
        }
        return ForwarderRule.init(Name.root(), _.default_upstream, _.default_protocol);
    }

    /// Strip privacy-sensitive EDNS0 options (ECS Client Subnet, NSID) from a forwarded `DnsMessage`.
    pub static fn sanitizePrivacyOptions(alloc: std.mem.Allocator, msg: *DnsMessage): usize {
        let removed: usize = 0;
        if (msg.edns != null) {
            if (msg.edns.?.removeOption(alloc, EdnsCode.Subnet)) {
                removed += 1;
            }
            if (msg.edns.?.removeOption(alloc, EdnsCode.NSID)) {
                removed += 1;
            }
        }
        return removed;
    }
}
