// Source: crates.io/trust-dns-proto@0.23.2 (RFC 8305 Happy Eyeballs DNS endpoint selection, wire dissector, dig formatter, latency telemetry)
// DNS Transport Failover Chain, RFC 8305 dual-stack endpoint interleaving, zero-copy WirePacketDissector,
// dig-style human-readable DnsMessage formatter, and LatencyHistogram / DnsHealthProbe.

import { bytesEq, readU16BE } from "cap:bin";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { BinDecoder } from "./serialize_binary.cp";
import { Name } from "./rr_domain.cp";
import { RecordType } from "./rr_types.cp";
import { Record } from "./rr_resource.cp";
import {
    DNS_HEADER_LEN,
    Header,
    HeaderCounts,
    OpCode,
    ResponseCode,
} from "./op_header.cp";
import { Query } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import { DnsAddr, Protocol } from "./xfer_request.cp";

const std = @import("std");

// ============================================================================
// WirePacketDissector (Zero-Copy Section Offset Scanner)
// ============================================================================

/// Byte offsets of every DNS section inside a raw wire packet.
@[Copy, Clone, Debug]
pub struct WireSectionOffsets {
    header_start: usize = 0;
    question_start: usize = DNS_HEADER_LEN;
    answer_start: usize = DNS_HEADER_LEN;
    authority_start: usize = DNS_HEADER_LEN;
    additional_start: usize = DNS_HEADER_LEN;
    end_offset: usize = DNS_HEADER_LEN;
    has_trailing_bytes: bool = false;
    trailing_byte_count: usize = 0;

    pub fn questionBytes(): usize { return _.answer_start - _.question_start; }
    pub fn answerBytes(): usize { return _.authority_start - _.answer_start; }
    pub fn authorityBytes(): usize { return _.additional_start - _.authority_start; }
    pub fn additionalBytes(): usize { return _.end_offset - _.additional_start; }
}

/// Zero-allocation wire packet dissector that scans a raw DNS packet to compute
/// section offsets, validate structural bounds, and detect trailing garbage bytes.
pub struct WirePacketDissector {
    static fn skipWireName(decoder: *BinDecoder): ProtoErr!void {
        let hops: usize = 0;
        while (true) {
            const len_byte = (decoder.pop()?).unverified();
            if (len_byte == 0) {
                return;
            }
            if ((len_byte & 0xC0) == 0xC0) {
                // Compression pointer consumes 1 additional byte and terminates the name
                * = decoder.pop()?;
                return;
            }
            if ((len_byte & 0xC0) != 0) {
                return error.UnrecognizedLabelCode;
            }
            decoder.advance(len_byte as usize)?;
            hops += 1;
            if (hops > 128) {
                return error.DomainNameTooLong;
            }
        }
    }

    static fn skipWireRecord(decoder: *BinDecoder): ProtoErr!void {
        WirePacketDissector.skipWireName(decoder)?;
        // TYPE (2) + CLASS (2) + TTL (4) + RDLENGTH (2)
        if (decoder.remaining() < 10) {
            return error.NotEnoughBytes;
        }
        decoder.advance(8)?;
        const rdlen = (decoder.readU16()?).unverified() as usize;
        decoder.advance(rdlen)?;
    }

    /// Dissect a raw DNS wire packet and return exact byte offsets of all 4 sections.
    pub static fn dissect(packet: []const u8): ProtoErr!WireSectionOffsets {
        let decoder = BinDecoder.init(packet);
        const hdr = Header.read(*decoder)?;
        let out = WireSectionOffsets {
            header_start: 0,
            question_start: decoder.getIndex(),
        };

        let i: u16 = 0;
        while (i < hdr.getQueryCount()) {
            WirePacketDissector.skipWireName(*decoder)?;
            decoder.advance(4)?; // QTYPE + QCLASS
            i += 1;
        }
        out.answer_start = decoder.getIndex();

        i = 0;
        while (i < hdr.getAnswerCount()) {
            WirePacketDissector.skipWireRecord(*decoder)?;
            i += 1;
        }
        out.authority_start = decoder.getIndex();

        i = 0;
        while (i < hdr.getNameServerCount()) {
            WirePacketDissector.skipWireRecord(*decoder)?;
            i += 1;
        }
        out.additional_start = decoder.getIndex();

        i = 0;
        while (i < hdr.getAdditionalCount()) {
            WirePacketDissector.skipWireRecord(*decoder)?;
            i += 1;
        }
        out.end_offset = decoder.getIndex();
        if (out.end_offset < packet.len) {
            out.has_trailing_bytes = true;
            out.trailing_byte_count = packet.len - out.end_offset;
        }
        return out;
    }
}

// ============================================================================
// dig-Style Human-Readable DnsMessage Formatter
// ============================================================================

/// Options controlling `formatMessageDig` output.
@[Copy, Clone, Debug]
pub struct DigFormatOptions {
    include_header: bool = true;
    include_question: bool = true;
    include_answers: bool = true;
    include_authority: bool = true;
    include_additional: bool = true;
    include_edns: bool = true;

    pub static fn full(): DigFormatOptions {
        return DigFormatOptions {};
    }

    pub static fn shortAnswersOnly(): DigFormatOptions {
        return DigFormatOptions {
            include_header: false,
            include_question: false,
            include_answers: true,
            include_authority: false,
            include_additional: false,
            include_edns: false,
        };
    }
}

/// Format a DNS `DnsMessage` in classic `dig` diagnostic output into an owned UTF-8 byte buffer.
pub fn formatMessageDig(
    alloc: std.mem.Allocator,
    msg: *const DnsMessage,
    opts: DigFormatOptions,
): ProtoErr![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    if (opts.include_header) {
        let hbuf: [128]u8 = [0; 128];
        const hstr = msg.getHeader().formatInto(hbuf[0..128])?;
        out.appendSlice(alloc, ";; ->>HEADER<<- ") catch return error.OutOfMemory;
        out.appendSlice(alloc, hstr) catch return error.OutOfMemory;
        out.appendSlice(alloc, "\n") catch return error.OutOfMemory;
    }

    if (opts.include_edns) {
        if (ed := msg.edns) {
            let ebuf: [96]u8 = [0; 96];
            const estr = ed.formatInto(ebuf[0..96])?;
            out.appendSlice(alloc, ";; OPT PSEUDOSECTION: ") catch return error.OutOfMemory;
            out.appendSlice(alloc, estr) catch return error.OutOfMemory;
            out.appendSlice(alloc, "\n") catch return error.OutOfMemory;
        }
    }

    if (opts.include_question && msg.queryCount() > 0) {
        out.appendSlice(alloc, ";; QUESTION SECTION:\n") catch return error.OutOfMemory;
        const qs = msg.queriesSlice();
        let i: usize = 0;
        while (i < qs.len) {
            let qbuf: [320]u8 = [0; 320];
            const qstr = qs[i].formatInto(qbuf[0..320])?;
            out.appendSlice(alloc, ";") catch return error.OutOfMemory;
            out.appendSlice(alloc, qstr) catch return error.OutOfMemory;
            out.appendSlice(alloc, "\n") catch return error.OutOfMemory;
            i += 1;
        }
    }

    if (opts.include_answers && msg.answerCount() > 0) {
        out.appendSlice(alloc, ";; ANSWER SECTION:\n") catch return error.OutOfMemory;
        const ans = msg.answersSlice();
        let i: usize = 0;
        while (i < ans.len) {
            let rbuf: [512]u8 = [0; 512];
            const rstr = ans[i].formatInto(rbuf[0..512])?;
            out.appendSlice(alloc, rstr) catch return error.OutOfMemory;
            out.appendSlice(alloc, "\n") catch return error.OutOfMemory;
            i += 1;
        }
    }

    if (opts.include_authority && msg.nameServerCount() > 0) {
        out.appendSlice(alloc, ";; AUTHORITY SECTION:\n") catch return error.OutOfMemory;
        const auths = msg.nameServersSlice();
        let i: usize = 0;
        while (i < auths.len) {
            let rbuf: [512]u8 = [0; 512];
            const rstr = auths[i].formatInto(rbuf[0..512])?;
            out.appendSlice(alloc, rstr) catch return error.OutOfMemory;
            out.appendSlice(alloc, "\n") catch return error.OutOfMemory;
            i += 1;
        }
    }

    if (opts.include_additional && msg.additionalCount() > 0) {
        out.appendSlice(alloc, ";; ADDITIONAL SECTION:\n") catch return error.OutOfMemory;
        const adds = msg.additionalsSlice();
        let i: usize = 0;
        while (i < adds.len) {
            let rbuf: [512]u8 = [0; 512];
            const rstr = adds[i].formatInto(rbuf[0..512])?;
            out.appendSlice(alloc, rstr) catch return error.OutOfMemory;
            out.appendSlice(alloc, "\n") catch return error.OutOfMemory;
            i += 1;
        }
    }

    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

// ============================================================================
// RFC 8305 Happy Eyeballs v2 Dual-Stack Endpoint Interleaver & Transport Failover
// ============================================================================

/// Candidate DNS endpoint with address, protocol, and preference weight.
@[Copy, Clone, Debug]
pub struct EndpointCandidate {
    addr: DnsAddr;
    protocol: Protocol = Protocol.Udp;
    preference: u16 = 100;
    failed: bool = false;

    pub static fn init(addr: DnsAddr, protocol: Protocol, preference: u16): EndpointCandidate {
        return EndpointCandidate {
            addr: addr,
            protocol: protocol,
            preference: preference,
        };
    }

    pub fn isV6(): bool { return _.addr.isV6(); }
    pub fn isEncrypted(): bool { return _.protocol.isEncrypted(); }
}

/// RFC 8305 §4 interleaver that alternates IPv6 and IPv4 DNS endpoints (preferring IPv6 first)
/// so dual-stack resolvers avoid head-of-line stalls when one address family is unreachable.
pub struct HappyEyeballsSelector {
    prefer_ipv6: bool = true;
    connection_attempt_delay_ms: u64 = 250;

    pub static fn init(prefer_ipv6: bool): HappyEyeballsSelector {
        return HappyEyeballsSelector {
            prefer_ipv6: prefer_ipv6,
        };
    }

    /// Interleave `input` candidates into `out_ordered` alternating IPv6 and IPv4 families.
    pub fn interleave(
        alloc: std.mem.Allocator,
        input: []const EndpointCandidate,
        out_ordered: *std.ArrayListUnmanaged(EndpointCandidate),
    ): ProtoErr!usize {
        let v6_list = std.ArrayListUnmanaged(EndpointCandidate).empty;
        defer v6_list.deinit(alloc);
        let v4_list = std.ArrayListUnmanaged(EndpointCandidate).empty;
        defer v4_list.deinit(alloc);

        let i: usize = 0;
        while (i < input.len) {
            if (!input[i].failed) {
                if (input[i].isV6()) {
                    v6_list.append(alloc, input[i]) catch return error.OutOfMemory;
                } else {
                    v4_list.append(alloc, input[i]) catch return error.OutOfMemory;
                }
            }
            i += 1;
        }

        let idx6: usize = 0;
        let idx4: usize = 0;
        let want_v6 = _.prefer_ipv6;
        let total: usize = 0;

        while (idx6 < v6_list.items.len || idx4 < v4_list.items.len) {
            if (want_v6 && idx6 < v6_list.items.len) {
                out_ordered.append(alloc, v6_list.items[idx6]) catch return error.OutOfMemory;
                idx6 += 1;
                total += 1;
            } else if (!want_v6 && idx4 < v4_list.items.len) {
                out_ordered.append(alloc, v4_list.items[idx4]) catch return error.OutOfMemory;
                idx4 += 1;
                total += 1;
            } else if (idx6 < v6_list.items.len) {
                out_ordered.append(alloc, v6_list.items[idx6]) catch return error.OutOfMemory;
                idx6 += 1;
                total += 1;
            } else if (idx4 < v4_list.items.len) {
                out_ordered.append(alloc, v4_list.items[idx4]) catch return error.OutOfMemory;
                idx4 += 1;
                total += 1;
            }
            want_v6 = !want_v6;
        }
        return total;
    }
}

/// Ordered transport failover chain (e.g. DoQ -> DoH -> DoT -> TCP -> UDP).
pub struct TransportFallbackChain {
    protocols: [6]Protocol = [Protocol.Quic, Protocol.Https, Protocol.Tls, Protocol.Tcp, Protocol.Udp, Protocol.Mdns];
    count: usize = 0;
    cursor: usize = 0;

    pub static fn encryptedFirst(): TransportFallbackChain {
        return TransportFallbackChain {
            protocols: [Protocol.Quic, Protocol.Https, Protocol.Tls, Protocol.Tcp, Protocol.Udp, Protocol.Mdns],
            count: 5,
            cursor: 0,
        };
    }

    pub static fn classicUdpThenTcp(): TransportFallbackChain {
        return TransportFallbackChain {
            protocols: [Protocol.Udp, Protocol.Tcp, Protocol.Udp, Protocol.Udp, Protocol.Udp, Protocol.Udp],
            count: 2,
            cursor: 0,
        };
    }

    pub fn current(): Protocol? {
        if (_.cursor >= _.count) {
            return null;
        }
        return _.protocols[_.cursor];
    }

    pub fn advance(*_): Protocol? {
        if (_.cursor + 1 >= _.count) {
            _.cursor = _.count;
            return null;
        }
        _.cursor += 1;
        return _.protocols[_.cursor];
    }

    pub fn reset(*_) { _.cursor = 0; }
    pub fn remaining(): usize { return if (_.cursor >= _.count) 0 else (_.count - _.cursor); }
}

// ============================================================================
// LatencyHistogram & DnsHealthProbe (Fixed-Bucket Telemetry)
// ============================================================================

/// Fixed-bucket logarithmic latency histogram (ms):
/// [<=1, <=5, <=10, <=25, <=50, <=100, <=250, <=500, <=1000, >1000].
pub struct LatencyHistogram {
    buckets: [10]u64 = [0; 10];
    count: u64 = 0;
    sum_ms: u64 = 0;
    min_ms: u64 = 0xFFFFFFFFFFFFFFFF;
    max_ms: u64 = 0;

    pub static fn init(): LatencyHistogram {
        return LatencyHistogram {};
    }

    pub fn observe(*_, latency_ms: u64) {
        _.count += 1;
        _.sum_ms += latency_ms;
        if (latency_ms < _.min_ms) { _.min_ms = latency_ms; }
        if (latency_ms > _.max_ms) { _.max_ms = latency_ms; }

        const idx: usize = if (latency_ms <= 1) 0
            else if (latency_ms <= 5) 1
            else if (latency_ms <= 10) 2
            else if (latency_ms <= 25) 3
            else if (latency_ms <= 50) 4
            else if (latency_ms <= 100) 5
            else if (latency_ms <= 250) 6
            else if (latency_ms <= 500) 7
            else if (latency_ms <= 1000) 8
            else 9;
        _.buckets[idx] += 1;
    }

    pub fn totalCount(): u64 { return _.count; }
    pub fn meanMs(): u64 { return if (_.count == 0) 0 else (_.sum_ms / _.count); }
    pub fn minMs(): u64 { return if (_.count == 0) 0 else _.min_ms; }
    pub fn maxMs(): u64 { return _.max_ms; }

    /// Estimate the latency bucket upper bound (ms) at percentile `pct` (0..100, e.g. 50, 95, 99).
    pub fn percentileUpperBoundMs(pct: u64): u64 {
        if (_.count == 0) { return 0; }
        const bounds: [10]u64 = [1, 5, 10, 25, 50, 100, 250, 500, 1000, 5000];
        const target = (_.count * pct + 99) / 100;
        let cum: u64 = 0;
        let i: usize = 0;
        while (i < 10) {
            cum += _.buckets[i];
            if (cum >= target) {
                return bounds[i];
            }
            i += 1;
        }
        return _.max_ms;
    }
}
