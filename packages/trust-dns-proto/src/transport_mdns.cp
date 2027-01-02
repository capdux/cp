// Source: crates.io/trust-dns-proto@0.23.2 (src/multicast/*)
// Multicast DNS (mDNS, RFC 6762) and DNS-SD (RFC 6763):
// MdnsQueryType, MdnsStream, MdnsClientStream, multicast addresses (224.0.0.251:5353, [ff02::fb]:5353),
// QU/QM unicast-response bit, cache-flush bit, .local. validation, and known-answer suppression.

import { bytesEq } from "cap:bin";
import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { Name, LowerName } from "./rr_domain.cp";
import { DNSClass, RecordType } from "./rr_types.cp";
import { RData } from "./rr_record_data.cp";
import { PTR, SRV, TXT } from "./rr_rdata_basic.cp";
import { Record } from "./rr_resource.cp";
import {
    Header,
    MessageType,
    OpCode,
    ResponseCode,
} from "./op_header.cp";
import { Query, MDNS_UNICAST_RESPONSE_BIT } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DNS_PORT_MDNS,
    DnsAddr,
    Protocol,
    SerialMessage,
    DnsRequestOptions,
    DnsRequest,
    DnsResponse,
} from "./xfer_request.cp";

const std = @import("std");

/// Standard mDNS multicast port (RFC 6762 §5.1).
pub const MDNS_PORT: u16 = DNS_PORT_MDNS;
/// Cache-flush bit in RRCLASS high bit for mDNS responses (RFC 6762 §10.2).
pub const MDNS_CACHE_FLUSH_BIT: u16 = 0x8000;
/// Recommended TTL for host/address/SRV mDNS records (120 seconds, RFC 6762 §10).
pub const MDNS_HOST_TTL_SECS: u32 = 120;
/// Recommended TTL for other mDNS records such as PTR/TXT (75 minutes = 4500s, RFC 6762 §10).
pub const MDNS_OTHER_TTL_SECS: u32 = 4500;
/// Maximum mDNS UDP payload size (9000 bytes jumbo / 1472 typical Ethernet, RFC 6762 §17).
pub const MDNS_MAX_PACKET_SIZE: usize = 9000;
/// Default IPv4 multicast TTL / IPv6 hop limit for mDNS (RFC 6762 §11 = 255).
pub const MDNS_MULTICAST_HOP_LIMIT: u8 = 255;

/// Standard IPv4 mDNS multicast destination `224.0.0.251:5353`.
pub fn mdnsIpv4Addr(): DnsAddr {
    return DnsAddr.mdnsV4();
}

/// Standard IPv6 mDNS multicast destination `[ff02::fb]:5353`.
pub fn mdnsIpv6Addr(): DnsAddr {
    return DnsAddr.mdnsV6();
}

// ============================================================================
// MdnsQueryType (src/multicast/mdns_stream.rs)
// ============================================================================

/// Mode of mDNS query transmission (mirrors `multicast::MdnsQueryType`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MdnsQueryType: u8 {
    /// One-shot legacy/unicast query expecting a single response.
    OneShot = 0,
    /// One-shot query joining the multicast group (`224.0.0.251:5353` / `[ff02::fb]:5353`).
    OneShotJoin = 1,
    /// One-shot query refreshing an existing cache entry.
    OneShotRefresh = 2,
    /// Continuous multicast listener collecting responses over time (RFC 6762 §5.2).
    Continuous = 3,

    pub fn expectsMultiple(): bool {
        return _ == MdnsQueryType.Continuous;
    }

    pub fn joinsMulticastGroup(): bool {
        return _ != MdnsQueryType.OneShot;
    }

    pub fn prefersUnicastResponse(): bool {
        return _ == MdnsQueryType.OneShot || _ == MdnsQueryType.OneShotRefresh;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .OneShot => "OneShot",
            .OneShotJoin => "OneShotJoin",
            .OneShotRefresh => "OneShotRefresh",
            .Continuous => "Continuous",
        };
    }
}

// ============================================================================
// RFC 6762 Domain, Cache-Flush Bit & Header Compliance Helpers
// ============================================================================

/// Returns true if `name` falls inside the mDNS `.local.` top-level domain (RFC 6762 §3).
pub fn isMdnsLocalDomain(name: Name): bool {
    const local_zone = Name.fromAscii("local.") catch return false;
    return local_zone.zoneOf(name) && !name.equals(local_zone);
}

/// Returns true if `name` is a link-local reverse lookup domain (`254.169.in-addr.arpa.` or `8.e.f.ip6.arpa.`).
pub fn isMdnsLinkLocalReverse(name: Name): bool {
    const v4_rev = Name.fromAscii("254.169.in-addr.arpa.") catch return false;
    if (v4_rev.zoneOf(name)) {
        return true;
    }
    const v6_rev = Name.fromAscii("8.e.f.ip6.arpa.") catch return false;
    return v6_rev.zoneOf(name);
}

/// Validate that `name` is eligible for Multicast DNS resolution per RFC 6762 §3.
pub fn isValidMdnsName(name: Name): bool {
    return isMdnsLocalDomain(name) || isMdnsLinkLocalReverse(name);
}

/// Check if a raw 16-bit RRCLASS field has the RFC 6762 §10.2 cache-flush bit set.
pub fn hasCacheFlushBit(raw_rrclass: u16): bool {
    return (raw_rrclass & MDNS_CACHE_FLUSH_BIT) != 0;
}

/// Set the RFC 6762 §10.2 cache-flush bit on a raw 16-bit RRCLASS value.
pub fn withCacheFlushBit(raw_rrclass: u16): u16 {
    return raw_rrclass | MDNS_CACHE_FLUSH_BIT;
}

/// Strip the RFC 6762 §10.2 cache-flush bit from a raw 16-bit RRCLASS value.
pub fn stripCacheFlushBit(raw_rrclass: u16): u16 {
    return raw_rrclass & (~MDNS_CACHE_FLUSH_BIT);
}

/// Validate RFC 6762 §18 header rules for an incoming mDNS multicast message.
pub struct MdnsHeaderCompliance {
    valid: bool = true;
    nonzero_opcode: bool = false;
    nonzero_rcode: bool = false;
    response_missing_aa: bool = false;
    query_has_rd: bool = false;

    pub fn isCompliant(): bool {
        return _.valid && !_.nonzero_opcode && !_.nonzero_rcode && !_.response_missing_aa;
    }
}

pub fn checkMdnsHeaderCompliance(h: Header): MdnsHeaderCompliance {
    let rep = MdnsHeaderCompliance {};
    if (h.getOpCode() != OpCode.Query) {
        rep.nonzero_opcode = true;
        rep.valid = false;
    }
    if (!h.getResponseCode().isNoError()) {
        rep.nonzero_rcode = true;
        rep.valid = false;
    }
    if (h.isResponse() && !h.isAuthoritative()) {
        rep.response_missing_aa = true;
        rep.valid = false;
    }
    if (h.isQuery() && h.isRecursionDesired()) {
        rep.query_has_rd = true;
    }
    return rep;
}

// ============================================================================
// RFC 6762 §7.1 Known-Answer Suppression
// ============================================================================

/// Known-answer record carried in an mDNS query's Answer section (RFC 6762 §7.1).
@[Copy, Clone, Debug]
pub struct MdnsKnownAnswer {
    name: LowerName = LowerName.fromName(Name.root());
    record_type: RecordType = RecordType.A;
    remaining_ttl: u32 = 0;

    pub static fn fromRecord(rec: *const Record): MdnsKnownAnswer {
        return MdnsKnownAnswer {
            name: LowerName.fromName(rec.getName()),
            record_type: rec.getRecordType(),
            remaining_ttl: rec.getTtl(),
        };
    }

    /// RFC 6762 §7.1: Suppress an authoritative answer if the querier's known answer
    /// has at least half (50%) of the authoritative record's original TTL remaining.
    pub fn shouldSuppress(auth_rec: *const Record): bool {
        if (!_.name.equals(LowerName.fromName(auth_rec.getName()))) {
            return false;
        }
        if (!_.record_type.equals(auth_rec.getRecordType())) {
            return false;
        }
        const half_ttl = auth_rec.getTtl() / 2;
        return _.remaining_ttl >= half_ttl;
    }
}

/// Filter a slice of authoritative candidate `Record`s against a query's known-answer list.
/// Returns the number of records that should still be sent (i.e. NOT suppressed).
pub fn countUnsuppressedAnswers(
    auth_records: []const Record,
    known_answers: []const MdnsKnownAnswer,
): usize {
    let send_count: usize = 0;
    let i: usize = 0;
    while (i < auth_records.len) {
        let suppressed = false;
        let k: usize = 0;
        while (k < known_answers.len) {
            if (known_answers[k].shouldSuppress(&auth_records[i])) {
                suppressed = true;
                break;
            }
            k += 1;
        }
        if (!suppressed) {
            send_count += 1;
        }
        i += 1;
    }
    return send_count;
}

// ============================================================================
// MdnsStream & MdnsClientStream (src/multicast/mdns_stream.rs, mdns_client_stream.rs)
// ============================================================================

/// Telemetry counters for mDNS streams.
@[Copy, Clone, Debug]
pub struct MdnsStreamStats {
    queries_sent: u64 = 0;
    responses_received: u64 = 0;
    unicast_queries: u64 = 0;
    multicast_queries: u64 = 0;
    invalid_packets_dropped: u64 = 0;
    known_answers_attached: u64 = 0;

    pub static fn zero(): MdnsStreamStats {
        return MdnsStreamStats {};
    }
}

/// Multicast DNS datagram stream (mirrors `multicast::MdnsStream`).
pub struct MdnsStream {
    multicast_addr: DnsAddr = DnsAddr.mdnsV4();
    query_type: MdnsQueryType = MdnsQueryType.OneShotJoin;
    hop_limit: u8 = MDNS_MULTICAST_HOP_LIMIT;
    joined: bool = false;
    outbound: ManagedVec<SerialMessage>? = null;
    inbound: ManagedVec<SerialMessage>? = null;
    stats: MdnsStreamStats = MdnsStreamStats.zero();

    pub static fn init(multicast_addr: DnsAddr, query_type: MdnsQueryType): ProtoErr!MdnsStream {
        if (!multicast_addr.isMulticast()) {
            return error.InvalidIpAddr;
        }
        return MdnsStream {
            multicast_addr: multicast_addr,
            query_type: query_type,
            joined: query_type.joinsMulticastGroup(),
        };
    }

    pub static fn newIpv4(query_type: MdnsQueryType): MdnsStream {
        return MdnsStream {
            multicast_addr: DnsAddr.mdnsV4(),
            query_type: query_type,
            joined: query_type.joinsMulticastGroup(),
        };
    }

    pub static fn newIpv6(query_type: MdnsQueryType): MdnsStream {
        return MdnsStream {
            multicast_addr: DnsAddr.mdnsV6(),
            query_type: query_type,
            joined: query_type.joinsMulticastGroup(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.outbound != null) {
            let i: usize = 0;
            while (i < _.outbound.?.items.len) {
                _.outbound.?.items[i].deinit(alloc);
                i += 1;
            }
            _.outbound.?.deinit();
            _.outbound = null;
        }
        if (_.inbound != null) {
            let i: usize = 0;
            while (i < _.inbound.?.items.len) {
                _.inbound.?.items[i].deinit(alloc);
                i += 1;
            }
            _.inbound.?.deinit();
            _.inbound = null;
        }
        _.joined = false;
    }

    pub fn getMulticastAddr(): DnsAddr { return _.multicast_addr; }
    pub fn getQueryType(): MdnsQueryType { return _.query_type; }
    pub fn isJoined(): bool { return _.joined; }
    pub fn getHopLimit(): u8 { return _.hop_limit; }
    pub fn getStats(): MdnsStreamStats { return _.stats; }
    pub fn outboundCount(): usize {
        if (_.outbound == null) { return 0; }
        return _.outbound.?.items.len;
    }
    pub fn inboundCount(): usize {
        if (_.inbound == null) { return 0; }
        return _.inbound.?.items.len;
    }

    /// Enqueue an mDNS wire packet destined for the multicast group.
    pub fn sendPacket(*_, alloc: std.mem.Allocator, msg: SerialMessage): ProtoErr!void {
        let owned = SerialMessage { message: msg.message, owned: msg.owned, addr: msg.addr };
        if (owned.len() > MDNS_MAX_PACKET_SIZE) {
            owned.deinit(alloc);
            return error.MaxBufferSizeExceeded;
        }
        if (_.outbound == null) {
            _.outbound = ManagedVec<SerialMessage>.init(alloc);
        }
        _.outbound.?.push(owned) catch {
            owned.deinit(alloc);
            return error.OutOfMemory;
        };
        _.stats.queries_sent += 1;
    }

    pub fn popOutbound(*_): SerialMessage? {
        if (_.outbound == null || _.outbound.?.items.len == 0) {
            return null;
        }
        return _.outbound.?.orderedRemove(0);
    }

    /// Feed an incoming mDNS packet from the multicast socket.
    pub fn feedInbound(*_, alloc: std.mem.Allocator, msg: SerialMessage): ProtoErr!void {
        let owned = SerialMessage { message: msg.message, owned: msg.owned, addr: msg.addr };
        if (owned.len() < 12) {
            owned.deinit(alloc);
            _.stats.invalid_packets_dropped += 1;
            return error.NotEnoughBytes;
        }
        if (_.inbound == null) {
            _.inbound = ManagedVec<SerialMessage>.init(alloc);
        }
        _.inbound.?.push(owned) catch {
            owned.deinit(alloc);
            return error.OutOfMemory;
        };
        _.stats.responses_received += 1;
    }

    pub fn popInbound(*_): SerialMessage? {
        if (_.inbound == null || _.inbound.?.items.len == 0) {
            return null;
        }
        return _.inbound.?.orderedRemove(0);
    }
}

/// Client-side Multicast DNS stream (mirrors `multicast::MdnsClientStream`).
/// Enforces `.local.` domain rules, sets RFC 6762 header flags (`ID=0`, `RD=0`),
/// configures QU/QM unicast-response bits, attaches known answers, and decodes responses.
pub struct MdnsClientStream {
    stream: MdnsStream;
    strict_local_domain: bool = true;
    known_answers: ManagedVec<Record>? = null;

    pub static fn init(multicast_addr: DnsAddr, query_type: MdnsQueryType): ProtoErr!MdnsClientStream {
        return MdnsClientStream {
            stream: MdnsStream.init(multicast_addr, query_type)?,
        };
    }

    pub static fn newIpv4(query_type: MdnsQueryType): MdnsClientStream {
        return MdnsClientStream {
            stream: MdnsStream.newIpv4(query_type),
        };
    }

    pub static fn newIpv6(query_type: MdnsQueryType): MdnsClientStream {
        return MdnsClientStream {
            stream: MdnsStream.newIpv6(query_type),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stream.deinit(alloc);
        if (_.known_answers != null) {
            let i: usize = 0;
            while (i < _.known_answers.?.items.len) {
                _.known_answers.?.items[i].deinit(alloc);
                i += 1;
            }
            _.known_answers.?.deinit();
            _.known_answers = null;
        }
    }

    pub fn setStrictLocalDomain(*_, strict: bool) { _.strict_local_domain = strict; }
    pub fn getStats(): MdnsStreamStats { return _.stream.getStats(); }
    pub fn getMulticastAddr(): DnsAddr { return _.stream.getMulticastAddr(); }

    /// Register a known-answer record to include in subsequent mDNS queries (RFC 6762 §7.1).
    pub fn addKnownAnswer(*_, alloc: std.mem.Allocator, rec: Record): ProtoErr!void {
        const cloned = rec.clone(alloc)?;
        if (_.known_answers == null) {
            _.known_answers = ManagedVec<Record>.init(alloc);
        }
        _.known_answers.?.push(cloned) catch {
            let tmp = cloned;
            tmp.deinit(alloc);
            return error.OutOfMemory;
        };
    }

    /// Encode and enqueue an mDNS query according to RFC 6762 rules.
    pub fn sendQuery(*_, alloc: std.mem.Allocator, q: Query): ProtoErr!void {
        if (_.strict_local_domain && !isValidMdnsName(q.getName())) {
            return error.InvalidName;
        }
        let query_copy = q;
        const qu = _.stream.getQueryType().prefersUnicastResponse();
        query_copy.setMdnsUnicastResponse(qu);
        if (qu) {
            _.stream.stats.unicast_queries += 1;
        } else {
            _.stream.stats.multicast_queries += 1;
        }

        // RFC 6762 §18.1: Multicast queries MUST have ID=0 and RD=0
        let msg = DnsMessage.new();
        defer msg.deinit(alloc);
        msg.setId(0);
        msg.setMessageType(MessageType.Query);
        msg.setOpCode(OpCode.Query);
        msg.setRecursionDesired(false);
        msg.addQuery(alloc, query_copy)?;

        // Attach known answers (RFC 6762 §7.1)
        if (_.known_answers != null) {
            let i: usize = 0;
            while (i < _.known_answers.?.items.len) {
                const ka = _.known_answers.?.items[i].clone(alloc)?;
                msg.addAnswer(alloc, ka)?;
                _.stream.stats.known_answers_attached += 1;
                i += 1;
            }
        }

        const serial = SerialMessage.fromMessage(alloc, &msg, _.stream.getMulticastAddr())?;
        return _.stream.sendPacket(alloc, serial);
    }

    pub fn popOutgoing(*_): SerialMessage? {
        return _.stream.popOutbound();
    }

    /// Feed an incoming multicast datagram and decode it into a `DnsResponse` if RFC 6762 compliant.
    pub fn receivePacket(*_, alloc: std.mem.Allocator, serial: *const SerialMessage): ProtoErr!(DnsResponse?) {
        let resp = DnsResponse.fromSerialMessage(alloc, serial, Protocol.Mdns) catch {
            _.stream.stats.invalid_packets_dropped += 1;
            return null;
        };
        const comp = checkMdnsHeaderCompliance(resp.getHeader());
        if (!comp.isCompliant() || !resp.getHeader().isResponse()) {
            resp.deinit(alloc);
            _.stream.stats.invalid_packets_dropped += 1;
            return null;
        }
        _.stream.stats.responses_received += 1;
        return resp;
    }
}

// ============================================================================
// DNS-SD Service Discovery Helpers (RFC 6763 over mDNS)
// ============================================================================

/// Structured DNS-SD service instance descriptor (`<Instance>.<Service>.local.`).
pub struct MdnsServiceDescriptor {
    service_type: Name = Name.root();
    instance_name: Name = Name.root();
    host_target: Name = Name.root();
    port: u16 = 0;
    priority: u16 = 0;
    weight: u16 = 0;

    pub static fn init(
        service_type_ascii: []const u8,
        instance_ascii: []const u8,
        host_ascii: []const u8,
        port: u16,
    ): ProtoErr!MdnsServiceDescriptor {
        const st = Name.fromAscii(service_type_ascii)?;
        const inst = Name.fromAscii(instance_ascii)?;
        const host = Name.fromAscii(host_ascii)?;
        if (!isMdnsLocalDomain(st) || !isMdnsLocalDomain(inst) || !isMdnsLocalDomain(host)) {
            return error.InvalidName;
        }
        return MdnsServiceDescriptor {
            service_type: st,
            instance_name: inst,
            host_target: host,
            port: port,
        };
    }

    /// Build an authoritative mDNS announcement `DnsMessage` (PTR + SRV) for this service instance.
    pub fn buildAnnouncementMessage(alloc: std.mem.Allocator): ProtoErr!DnsMessage {
        let msg = DnsMessage.new();
        errdefer msg.deinit(alloc);
        msg.setId(0);
        msg.setMessageType(MessageType.Response);
        msg.setOpCode(OpCode.Query);
        msg.setAuthoritative(true);

        const ptr_rec = Record.fromRdata(_.service_type, MDNS_OTHER_TTL_SECS, RData { PTR: PTR.init(_.instance_name) });
        msg.addAnswer(alloc, ptr_rec)?;

        const srv = SRV.init(_.priority, _.weight, _.port, _.host_target);
        const srv_rec = Record.fromRdata(_.instance_name, MDNS_HOST_TTL_SECS, RData { SRV: srv });
        msg.addAdditional(alloc, srv_rec)?;

        return msg;
    }
}
