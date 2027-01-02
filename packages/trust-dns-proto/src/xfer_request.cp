// Source: crates.io/trust-dns-proto@0.23.2 (src/xfer/serial_message.rs, dns_request.rs, dns_response.rs, dns_handle.rs, mod.rs)
// Transport-independent DNS wire transfer primitives: DnsAddr, Protocol, SerialMessage,
// DnsRequestOptions, DnsRequest, DnsResponse, DnsResponseStream, FirstAnswer, DnsRequestSender, DnsHandle.

import { bytesEq, readU16BE, writeU16BE } from "cap:bin";
import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { BinEncoder, BinDecoder, dupeBytes } from "./serialize_binary.cp";
import { Name } from "./rr_domain.cp";
import { DNSClass, RecordType } from "./rr_types.cp";
import { Record } from "./rr_resource.cp";
import {
    DNS_HEADER_LEN,
    Header,
    MessageType,
    OpCode,
    ResponseCode,
    peekMessageId,
    patchMessageId,
    peekIsResponse,
    peekIsTruncated,
    peekBaseResponseCode,
} from "./op_header.cp";
import { Query, LowerQuery, Edns, DEFAULT_EDNS_PAYLOAD_SIZE } from "./op_query.cp";
import { DnsMessage, MessageFinalizer } from "./op_message.cp";

const std = @import("std");

/// Default DNS server ports per transport protocol.
pub const DNS_PORT_UDP: u16 = 53;
pub const DNS_PORT_TCP: u16 = 53;
pub const DNS_PORT_TLS: u16 = 853;
pub const DNS_PORT_HTTPS: u16 = 443;
pub const DNS_PORT_QUIC: u16 = 853;
pub const DNS_PORT_MDNS: u16 = 5353;

/// Default maximum wire packet size for UDP without EDNS0.
pub const DEFAULT_UDP_PACKET_SIZE: usize = 512;
/// Default channel buffer capacity for request/response queues.
pub const DEFAULT_XFER_BUFFER_SIZE: usize = 256;

// ============================================================================
// Protocol (Transport Protocol Enumeration)
// ============================================================================

/// Transport protocol used for a DNS exchange.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Protocol: u8 {
    Udp = 0,
    Tcp = 1,
    Tls = 2,
    Https = 3,
    Quic = 4,
    Mdns = 5,

    pub fn defaultPort(): u16 {
        return switch (_) {
            .Udp => DNS_PORT_UDP,
            .Tcp => DNS_PORT_TCP,
            .Tls => DNS_PORT_TLS,
            .Https => DNS_PORT_HTTPS,
            .Quic => DNS_PORT_QUIC,
            .Mdns => DNS_PORT_MDNS,
        };
    }

    pub fn isEncrypted(): bool {
        return _ == Protocol.Tls || _ == Protocol.Https || _ == Protocol.Quic;
    }

    pub fn isDatagram(): bool {
        return _ == Protocol.Udp || _ == Protocol.Mdns;
    }

    pub fn isStream(): bool {
        return _ == Protocol.Tcp || _ == Protocol.Tls || _ == Protocol.Https || _ == Protocol.Quic;
    }

    pub fn supportsPipelining(): bool {
        return _ == Protocol.Tcp || _ == Protocol.Tls || _ == Protocol.Https || _ == Protocol.Quic;
    }

    pub fn requiresZeroMessageId(): bool {
        return _ == Protocol.Quic || _ == Protocol.Https;
    }

    pub fn alpnProtocol(): ([]const u8)? {
        return switch (_) {
            .Tls => "dot",
            .Https => "h2",
            .Quic => "doq",
            else => null,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Udp => "UDP",
            .Tcp => "TCP",
            .Tls => "TLS",
            .Https => "HTTPS",
            .Quic => "QUIC",
            .Mdns => "MDNS",
        };
    }
}

// ============================================================================
// DnsAddr (IPv4 / IPv6 Socket Address)
// ============================================================================

/// Address family tag for `DnsAddr`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IpFamily: u8 {
    V4 = 4,
    V6 = 6,
}

/// Transport-independent IPv4/IPv6 socket address (`ip:port`).
@[Copy, Clone, Debug]
pub struct DnsAddr {
    family: IpFamily = IpFamily.V4;
    octets: [16]u8 = [0; 16];
    port: u16 = DNS_PORT_UDP;

    pub static fn initV4(a: u8, b: u8, c: u8, d: u8, port: u16): DnsAddr {
        let addr = DnsAddr {
            family: IpFamily.V4,
            port: port,
        };
        addr.octets[0] = a;
        addr.octets[1] = b;
        addr.octets[2] = c;
        addr.octets[3] = d;
        return addr;
    }

    pub static fn fromV4Bytes(bytes: [4]u8, port: u16): DnsAddr {
        return DnsAddr.initV4(bytes[0], bytes[1], bytes[2], bytes[3], port);
    }

    pub static fn initV6(bytes: [16]u8, port: u16): DnsAddr {
        return DnsAddr {
            family: IpFamily.V6,
            octets: bytes,
            port: port,
        };
    }

    pub static fn localhostV4(port: u16): DnsAddr {
        return DnsAddr.initV4(127, 0, 0, 1, port);
    }

    pub static fn localhostV6(port: u16): DnsAddr {
        let b: [16]u8 = [0; 16];
        b[15] = 1;
        return DnsAddr.initV6(b, port);
    }

    pub static fn unspecifiedV4(port: u16): DnsAddr {
        return DnsAddr.initV4(0, 0, 0, 0, port);
    }

    pub static fn unspecifiedV6(port: u16): DnsAddr {
        let b: [16]u8 = [0; 16];
        return DnsAddr.initV6(b, port);
    }

    /// Standard mDNS IPv4 multicast destination `224.0.0.251:5353`.
    pub static fn mdnsV4(): DnsAddr {
        return DnsAddr.initV4(224, 0, 0, 251, DNS_PORT_MDNS);
    }

    /// Standard mDNS IPv6 multicast destination `[ff02::fb]:5353`.
    pub static fn mdnsV6(): DnsAddr {
        let b: [16]u8 = [0; 16];
        b[0] = 0xFF;
        b[1] = 0x02;
        b[15] = 0xFB;
        return DnsAddr.initV6(b, DNS_PORT_MDNS);
    }

    pub fn isV4(): bool { return _.family == IpFamily.V4; }
    pub fn isV6(): bool { return _.family == IpFamily.V6; }
    pub fn getPort(): u16 { return _.port; }
    pub fn setPort(*_, port: u16) { _.port = port; }

    pub fn v4Bytes(): [4]u8 {
        const out: [4]u8 = [_.octets[0], _.octets[1], _.octets[2], _.octets[3]];
        return out;
    }

    pub fn v6Bytes(): [16]u8 {
        return _.octets;
    }

    pub fn isMulticast(): bool {
        if (_.family == IpFamily.V4) {
            return (_.octets[0] & 0xF0) == 0xE0;
        }
        return _.octets[0] == 0xFF;
    }

    pub fn isLoopback(): bool {
        if (_.family == IpFamily.V4) {
            return _.octets[0] == 127;
        }
        let i: usize = 0;
        while (i < 15) {
            if (_.octets[i] != 0) { return false; }
            i += 1;
        }
        return _.octets[15] == 1;
    }

    pub fn equals(other: DnsAddr): bool {
        if (_.family != other.family || _.port != other.port) {
            return false;
        }
        const n: usize = if (_.family == IpFamily.V4) 4 else 16;
        let i: usize = 0;
        while (i < n) {
            if (_.octets[i] != other.octets[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        if (dst.len < 48) {
            return error.BufferTooSmall;
        }
        let pos: usize = 0;
        if (_.family == IpFamily.V4) {
            pos = fmtU64Into(dst, pos, _.octets[0] as u64);
            pos = fmtStrInto(dst, pos, ".");
            pos = fmtU64Into(dst, pos, _.octets[1] as u64);
            pos = fmtStrInto(dst, pos, ".");
            pos = fmtU64Into(dst, pos, _.octets[2] as u64);
            pos = fmtStrInto(dst, pos, ".");
            pos = fmtU64Into(dst, pos, _.octets[3] as u64);
            pos = fmtStrInto(dst, pos, ":");
            pos = fmtU64Into(dst, pos, _.port as u64);
            return dst[0..pos];
        }
        pos = fmtStrInto(dst, pos, "[v6]:");
        pos = fmtU64Into(dst, pos, _.port as u64);
        return dst[0..pos];
    }
}

// ============================================================================
// SerialMessage (Raw Wire Bytes + Remote Socket Address)
// ============================================================================

/// A serialized DNS wire message paired with its peer `DnsAddr` (mirrors `xfer::SerialMessage`).
pub struct SerialMessage {
    message: []u8 = "";
    owned: bool = false;
    addr: DnsAddr = DnsAddr.unspecifiedV4(DNS_PORT_UDP);

    /// Construct a `SerialMessage` by copying `bytes` into an owned buffer.
    pub static fn init(alloc: std.mem.Allocator, raw_bytes: []const u8, addr: DnsAddr): ProtoErr!SerialMessage {
        const copy = dupeBytes(alloc, raw_bytes)?;
        return SerialMessage {
            message: copy,
            owned: true,
            addr: addr,
        };
    }

    /// Construct a `SerialMessage` taking ownership of an already-allocated byte slice.
    pub static fn fromOwned(raw_bytes: []u8, addr: DnsAddr): SerialMessage {
        return SerialMessage {
            message: raw_bytes,
            owned: raw_bytes.len > 0,
            addr: addr,
        };
    }

    /// Encode a structured `DnsMessage` into a `SerialMessage` targeting `addr`.
    pub static fn fromMessage(alloc: std.mem.Allocator, msg: *const DnsMessage, addr: DnsAddr): ProtoErr!SerialMessage {
        const wire = msg.toBytes(alloc)?;
        return SerialMessage.fromOwned(wire, addr);
    }

    /// Encode a structured `DnsMessage` with a maximum wire size (setting TC if truncated).
    pub static fn fromMessageWithMaxSize(
        alloc: std.mem.Allocator,
        msg: *const DnsMessage,
        max_size: usize,
        addr: DnsAddr,
    ): ProtoErr!SerialMessage {
        const wire = msg.toBytesWithMaxSize(alloc, max_size)?;
        return SerialMessage.fromOwned(wire, addr);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.message.len > 0) {
            unsafe { alloc.free(_.message); }
        }
        _.message = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!SerialMessage {
        return SerialMessage.init(alloc, _.message, _.addr);
    }

    pub fn bytes(): []const u8 { return _.message; }
    pub fn bytesMut(*_): []u8 { return _.message; }
    pub fn len(): usize { return _.message.len; }
    pub fn isEmpty(): bool { return _.message.len == 0; }
    pub fn getAddr(): DnsAddr { return _.addr; }
    pub fn setAddr(*_, addr: DnsAddr) { _.addr = addr; }

    /// Fast peek of the 16-bit transaction ID without decoding the full packet.
    pub fn peekId(): ProtoErr!u16 {
        return peekMessageId(_.message);
    }

    /// Patch the 16-bit transaction ID in-place.
    pub fn setId(*_, new_id: u16): ProtoErr!void {
        return patchMessageId(_.message, new_id);
    }

    /// Fast peek of the QR bit.
    pub fn isResponse(): ProtoErr!bool {
        return peekIsResponse(_.message);
    }

    /// Fast peek of the TC bit.
    pub fn isTruncated(): ProtoErr!bool {
        return peekIsTruncated(_.message);
    }

    /// Fast peek of the base 4-bit RCODE.
    pub fn peekRcode(): ProtoErr!ResponseCode {
        return peekBaseResponseCode(_.message);
    }

    /// Decode the wire payload into a structured `DnsMessage`.
    pub fn toMessage(alloc: std.mem.Allocator): ProtoErr!DnsMessage {
        return DnsMessage.fromBytes(alloc, _.message);
    }

    /// Unwrap the owned byte buffer, leaving this `SerialMessage` empty.
    pub fn intoBytes(*_): []u8 {
        const out = _.message;
        _.message = "";
        _.owned = false;
        return out;
    }

    pub fn equals(other: SerialMessage): bool {
        return _.addr.equals(other.addr) && bytesEq(_.message, other.message);
    }
}

// ============================================================================
// DnsRequestOptions
// ============================================================================

/// Options controlling how a `DnsRequest` is encoded, sent, and matched.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DnsRequestOptions {
    /// When true, the transport may deliver multiple responses (e.g. AXFR/IXFR/mDNS).
    expects_multiple_responses: bool = false;
    /// Whether to attach an EDNS0 OPT pseudo-RR if not already present.
    use_edns: bool = true;
    /// Whether to set the DNSSEC OK (DO) bit in EDNS0.
    edns_set_dnssec_ok: bool = false;
    /// Maximum UDP payload size advertised in EDNS0.
    edns_max_payload: u16 = DEFAULT_EDNS_PAYLOAD_SIZE;
    /// Whether to enable 0x20 bit case randomization on QNAME (RFC draft-vixie-dnsext-dns0x20).
    case_randomization: bool = false;
    /// Whether to set RD=1 (Recursion Desired).
    recursion_desired: bool = true;
    /// Whether to set CD=1 (Checking Disabled).
    checking_disabled: bool = false;

    pub static fn defaultOptions(): DnsRequestOptions {
        return DnsRequestOptions {};
    }

    pub static fn dnssec(): DnsRequestOptions {
        return DnsRequestOptions {
            expects_multiple_responses: false,
            use_edns: true,
            edns_set_dnssec_ok: true,
            edns_max_payload: DEFAULT_EDNS_PAYLOAD_SIZE,
            case_randomization: false,
            recursion_desired: true,
            checking_disabled: false,
        };
    }

    pub static fn zoneTransfer(): DnsRequestOptions {
        return DnsRequestOptions {
            expects_multiple_responses: true,
            use_edns: true,
            edns_set_dnssec_ok: false,
            edns_max_payload: DEFAULT_EDNS_PAYLOAD_SIZE,
            case_randomization: false,
            recursion_desired: false,
            checking_disabled: false,
        };
    }

    pub static fn mdns(multi: bool): DnsRequestOptions {
        return DnsRequestOptions {
            expects_multiple_responses: multi,
            use_edns: false,
            edns_set_dnssec_ok: false,
            edns_max_payload: 512,
            case_randomization: false,
            recursion_desired: false,
            checking_disabled: false,
        };
    }
}

// ============================================================================
// DnsRequest
// ============================================================================

/// A DNS request ready to be dispatched over a `DnsRequestSender` / `DnsExchange`.
pub struct DnsRequest {
    message: DnsMessage = DnsMessage.new();
    options: DnsRequestOptions = DnsRequestOptions.defaultOptions();
    original_query: Query? = null;
    created_at_ms: u64 = 0;
    attempt_count: u32 = 0;

    /// Construct a `DnsRequest` from a `DnsMessage` and `DnsRequestOptions`.
    pub static fn init(msg: DnsMessage, options: DnsRequestOptions): DnsRequest {
        const orig_q = msg.firstQuery();
        return DnsRequest {
            message: msg,
            options: options,
            original_query: orig_q,
            created_at_ms: 0,
            attempt_count: 0,
        };
    }

    /// Construct a standard query `DnsRequest` for `(q, options)`.
    pub static fn fromQuery(
        alloc: std.mem.Allocator,
        id: u16,
        q: Query,
        options: DnsRequestOptions,
    ): ProtoErr!DnsRequest {
        let msg = DnsMessage.newQuery(alloc, id, q)?;
        errdefer msg.deinit(alloc);
        msg.setRecursionDesired(options.recursion_desired);
        msg.setCheckingDisabled(options.checking_disabled);
        if (options.use_edns) {
            msg.setEdns(alloc, Edns.withPayloadAndDnssec(options.edns_max_payload, options.edns_set_dnssec_ok));
        }
        return DnsRequest {
            message: msg,
            options: options,
            original_query: q,
            created_at_ms: 0,
            attempt_count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.message.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!DnsRequest {
        const cloned_msg = _.message.clone(alloc)?;
        return DnsRequest {
            message: cloned_msg,
            options: _.options,
            original_query: _.original_query,
            created_at_ms: _.created_at_ms,
            attempt_count: _.attempt_count,
        };
    }

    pub fn getMessage(*_): *const DnsMessage { return &_.message; }
    pub fn messageMut(*_): *DnsMessage { return &_.message; }
    pub fn getOptions(): DnsRequestOptions { return _.options; }
    pub fn setOptions(*_, opts: DnsRequestOptions) { _.options = opts; }
    pub fn getOriginalQuery(): Query? { return _.original_query; }
    pub fn getId(): u16 { return _.message.getId(); }
    pub fn setId(*_, id: u16) { _.message.setId(id); }
    pub fn getCreatedAtMs(): u64 { return _.created_at_ms; }
    pub fn setCreatedAtMs(*_, ts_ms: u64) { _.created_at_ms = ts_ms; }
    pub fn getAttemptCount(): u32 { return _.attempt_count; }
    pub fn incrementAttempt(*_) { _.attempt_count += 1; }

    /// Apply configured options (EDNS0, RD, CD) onto the underlying message before wire encoding.
    pub fn prepareForSend(*_, alloc: std.mem.Allocator) {
        _.message.setRecursionDesired(_.options.recursion_desired);
        _.message.setCheckingDisabled(_.options.checking_disabled);
        if (_.options.use_edns && !_.message.hasEdns()) {
            _.message.setEdns(
                alloc,
                Edns.withPayloadAndDnssec(_.options.edns_max_payload, _.options.edns_set_dnssec_ok),
            );
        }
    }

    /// Encode this request into a `SerialMessage` destined for `target_addr`.
    pub fn toSerialMessage(*_, alloc: std.mem.Allocator, target_addr: DnsAddr): ProtoErr!SerialMessage {
        return SerialMessage.fromMessage(alloc, &_.message, target_addr);
    }

    /// Consume and unwrap the inner `DnsMessage`.
    pub fn intoMessage(*_): DnsMessage {
        const out = _.message;
        _.message = DnsMessage.new();
        return out;
    }
}

// ============================================================================
// DnsResponse
// ============================================================================

/// A decoded DNS response paired with its original wire buffer and transport metadata.
pub struct DnsResponse {
    message: DnsMessage = DnsMessage.new();
    buffer: []u8 = "";
    buffer_owned: bool = false;
    from_addr: DnsAddr = DnsAddr.unspecifiedV4(DNS_PORT_UDP);
    protocol: Protocol = Protocol.Udp;
    rtt_ms: u64 = 0;

    /// Construct a `DnsResponse` from a `DnsMessage` and its raw wire buffer.
    pub static fn fromMessageAndBuffer(
        alloc: std.mem.Allocator,
        msg: DnsMessage,
        wire_bytes: []const u8,
        from_addr: DnsAddr,
        protocol: Protocol,
    ): ProtoErr!DnsResponse {
        const copy = dupeBytes(alloc, wire_bytes)?;
        return DnsResponse {
            message: msg,
            buffer: copy,
            buffer_owned: true,
            from_addr: from_addr,
            protocol: protocol,
            rtt_ms: 0,
        };
    }

    /// Construct a `DnsResponse` by encoding `msg` to wire bytes.
    pub static fn fromMessage(
        alloc: std.mem.Allocator,
        msg: DnsMessage,
        from_addr: DnsAddr,
        protocol: Protocol,
    ): ProtoErr!DnsResponse {
        const wire = msg.toBytes(alloc)?;
        return DnsResponse {
            message: msg,
            buffer: wire,
            buffer_owned: wire.len > 0,
            from_addr: from_addr,
            protocol: protocol,
            rtt_ms: 0,
        };
    }

    /// Decode a `DnsResponse` from a raw wire buffer.
    pub static fn fromBuffer(
        alloc: std.mem.Allocator,
        wire_bytes: []const u8,
        from_addr: DnsAddr,
        protocol: Protocol,
    ): ProtoErr!DnsResponse {
        const msg = DnsMessage.fromBytes(alloc, wire_bytes)?;
        errdefer {
            let tmp = msg;
            tmp.deinit(alloc);
        }
        return DnsResponse.fromMessageAndBuffer(alloc, msg, wire_bytes, from_addr, protocol);
    }

    /// Decode a `DnsResponse` from a `SerialMessage`.
    pub static fn fromSerialMessage(
        alloc: std.mem.Allocator,
        serial: *const SerialMessage,
        protocol: Protocol,
    ): ProtoErr!DnsResponse {
        return DnsResponse.fromBuffer(alloc, serial.bytes(), serial.getAddr(), protocol);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.message.deinit(alloc);
        if (_.buffer_owned && _.buffer.len > 0) {
            unsafe { alloc.free(_.buffer); }
        }
        _.buffer = "";
        _.buffer_owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!DnsResponse {
        const msg_copy = _.message.clone(alloc)?;
        errdefer {
            let tmp = msg_copy;
            tmp.deinit(alloc);
        }
        const buf_copy = dupeBytes(alloc, _.buffer)?;
        return DnsResponse {
            message: msg_copy,
            buffer: buf_copy,
            buffer_owned: buf_copy.len > 0,
            from_addr: _.from_addr,
            protocol: _.protocol,
            rtt_ms: _.rtt_ms,
        };
    }

    // --- Accessors ---
    pub fn getMessage(*_): *const DnsMessage { return &_.message; }
    pub fn messageMut(*_): *DnsMessage { return &_.message; }
    pub fn asBuffer(): []const u8 { return _.buffer; }
    pub fn getFromAddr(): DnsAddr { return _.from_addr; }
    pub fn getProtocol(): Protocol { return _.protocol; }
    pub fn getRttMs(): u64 { return _.rtt_ms; }
    pub fn setRttMs(*_, rtt_ms: u64) { _.rtt_ms = rtt_ms; }

    pub fn getHeader(): Header { return _.message.getHeader(); }
    pub fn getId(): u16 { return _.message.getId(); }
    pub fn getResponseCode(): ResponseCode { return _.message.getResponseCode(); }
    pub fn isTruncated(): bool { return _.message.isTruncated(); }
    pub fn isAuthoritative(): bool { return _.message.isAuthoritative(); }
    pub fn isAuthenticData(): bool { return _.message.isAuthenticData(); }
    pub fn isNxDomain(): bool { return _.message.getResponseCode().isNxDomain(); }
    pub fn isNoError(): bool { return _.message.getResponseCode().isNoError(); }
    pub fn isNegative(): bool { return _.message.isNegativeResponse(); }

    pub fn queries(): []const Query { return _.message.queriesSlice(); }
    pub fn answers(): []const Record { return _.message.answersSlice(); }
    pub fn nameServers(): []const Record { return _.message.nameServersSlice(); }
    pub fn additionals(): []const Record { return _.message.additionalsSlice(); }
    pub fn answerCount(): usize { return _.message.answerCount(); }
    pub fn minTtl(): u32? { return _.message.minTtl(); }

    pub fn containsAnswer(rt: RecordType): bool {
        return _.message.containsAnswer(rt);
    }

    /// Validate that this response matches a given `DnsRequest` (ID, QR=Response, QNAME/QTYPE/QCLASS).
    pub fn validateAgainstRequest(req: *const DnsRequest): bool {
        if (!_.message.getHeader().matchesRequest(req.message.getHeader())) {
            return false;
        }
        if (orig_q := req.original_query) {
            if (resp_q := _.message.firstQuery()) {
                if (!resp_q.equals(orig_q)) {
                    return false;
                }
            }
        }
        return true;
    }

    /// Consume and return the underlying `DnsMessage`.
    pub fn intoMessage(*_, alloc: std.mem.Allocator): DnsMessage {
        if (_.buffer_owned && _.buffer.len > 0) {
            unsafe { alloc.free(_.buffer); }
        }
        _.buffer = "";
        _.buffer_owned = false;
        const out = _.message;
        _.message = DnsMessage.new();
        return out;
    }
}

// ============================================================================
// DnsResponseStream & FirstAnswer
// ============================================================================

/// Stream of zero or more `DnsResponse` items returned for a single `DnsRequest`
/// (supports single-answer queries as well as multi-packet AXFR/IXFR/mDNS responses).
pub struct DnsResponseStream {
    items: ManagedVec<DnsResponse>? = null;
    cursor: usize = 0;
    closed: bool = false;
    terminal_error: ProtoErr? = null;

    pub static fn empty(): DnsResponseStream {
        return DnsResponseStream {};
    }

    pub static fn fromSingle(alloc: std.mem.Allocator, resp: DnsResponse): ProtoErr!DnsResponseStream {
        let s = DnsResponseStream {};
        s.items = ManagedVec<DnsResponse>.init(alloc);
        s.items.?.push(resp) catch {
            s.items.?.deinit();
            s.items = null;
            return error.OutOfMemory;
        };
        s.closed = true;
        return s;
    }

    pub static fn fromError(err_val: ProtoErr): DnsResponseStream {
        return DnsResponseStream {
            closed: true,
            terminal_error: err_val,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.items != null) {
            let i: usize = _.cursor;
            while (i < _.items.?.items.len) {
                _.items.?.items[i].deinit(alloc);
                i += 1;
            }
            _.items.?.deinit();
            _.items = null;
        }
        _.cursor = 0;
        _.closed = true;
    }

    pub fn push(*_, alloc: std.mem.Allocator, resp: DnsResponse): ProtoErr!void {
        if (_.items == null) {
            _.items = ManagedVec<DnsResponse>.init(alloc);
        }
        _.items.?.push(resp) catch return error.OutOfMemory;
    }

    pub fn setError(*_, err_val: ProtoErr) {
        _.terminal_error = err_val;
        _.closed = true;
    }

    pub fn finish(*_) {
        _.closed = true;
    }

    pub fn isClosed(): bool { return _.closed; }

    pub fn remaining(): usize {
        if (_.items == null || _.cursor >= _.items.?.items.len) {
            return 0;
        }
        return _.items.?.items.len - _.cursor;
    }

    pub fn isEmpty(): bool {
        return _.remaining() == 0;
    }

    /// Pop the next `DnsResponse` from the stream. Returns `null` when exhausted.
    pub fn next(*_): ProtoErr!(DnsResponse?) {
        if (_.items != null && _.cursor < _.items.?.items.len) {
            const resp = _.items.?.items[_.cursor];
            _.cursor += 1;
            return resp;
        }
        if (e := _.terminal_error) {
            _.terminal_error = null;
            return e;
        }
        return null;
    }

    /// Extract the first `DnsResponse` from the stream (mirrors `FirstAnswer`).
    pub fn firstAnswer(*_, alloc: std.mem.Allocator): ProtoErr!DnsResponse {
        return FirstAnswer.resolve(alloc, _);
    }
}

/// Combinator extracting the first `DnsResponse` from a `DnsResponseStream` and draining the rest.
pub struct FirstAnswer {
    pub static fn resolve(alloc: std.mem.Allocator, stream: *DnsResponseStream): ProtoErr!DnsResponse {
        const first_opt: DnsResponse? = stream.next() catch |e| return e;
        if (first := first_opt) {
            // Clean up any remaining buffered items in the stream.
            while (stream.remaining() > 0) {
                if (extra_opt := stream.next() catch null) {
                    let extra = extra_opt;
                    extra.deinit(alloc);
                }
            }
            return first;
        }
        return error.NoError;
    }
}

// ============================================================================
// SendMetrics, DnsRequestSender & DnsHandle
// ============================================================================

/// Counters tracking request/response throughput and error statistics.
@[Copy, Clone, Default, Debug]
pub struct SendMetrics {
    requests_sent: u64 = 0;
    responses_received: u64 = 0;
    errors_total: u64 = 0;
    truncated_responses: u64 = 0;
    retries_total: u64 = 0;
    bytes_sent: u64 = 0;
    bytes_received: u64 = 0;

    pub static fn zero(): SendMetrics {
        return SendMetrics {};
    }

    pub fn recordSend(*_, wire_len: usize) {
        _.requests_sent += 1;
        _.bytes_sent += wire_len as u64;
    }

    pub fn recordResponse(*_, wire_len: usize, truncated: bool) {
        _.responses_received += 1;
        _.bytes_received += wire_len as u64;
        if (truncated) {
            _.truncated_responses += 1;
        }
    }

    pub fn recordError(*_) {
        _.errors_total += 1;
    }

    pub fn recordRetry(*_) {
        _.retries_total += 1;
    }
}

/// Pluggable DNS request sender abstraction (mirrors `xfer::DnsRequestSender`).
/// Supports in-memory mock/loopback responder callbacks or queued wire dispatch.
pub struct DnsRequestSender {
    remote_addr: DnsAddr = DnsAddr.localhostV4(DNS_PORT_UDP);
    protocol: Protocol = Protocol.Udp;
    is_shutdown: bool = false;
    next_id: u16 = 1;
    metrics: SendMetrics = SendMetrics.zero();
    canned_responses: ManagedVec<DnsResponse>? = null;
    sent_requests: ManagedVec<SerialMessage>? = null;

    pub static fn init(remote_addr: DnsAddr, protocol: Protocol): DnsRequestSender {
        return DnsRequestSender {
            remote_addr: remote_addr,
            protocol: protocol,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.canned_responses != null) {
            let i: usize = 0;
            while (i < _.canned_responses.?.items.len) {
                _.canned_responses.?.items[i].deinit(alloc);
                i += 1;
            }
            _.canned_responses.?.deinit();
            _.canned_responses = null;
        }
        if (_.sent_requests != null) {
            let i: usize = 0;
            while (i < _.sent_requests.?.items.len) {
                _.sent_requests.?.items[i].deinit(alloc);
                i += 1;
            }
            _.sent_requests.?.deinit();
            _.sent_requests = null;
        }
    }

    pub fn getRemoteAddr(): DnsAddr { return _.remote_addr; }
    pub fn getProtocol(): Protocol { return _.protocol; }
    pub fn isShutdown(): bool { return _.is_shutdown; }
    pub fn getMetrics(): SendMetrics { return _.metrics; }
    pub fn sentCount(): usize {
        if (_.sent_requests == null) { return 0; }
        return _.sent_requests.?.items.len;
    }

    pub fn shutdown(*_) {
        _.is_shutdown = true;
    }

    /// Enqueue a response to be returned by the next `sendMessage` call (for deterministic testing/bridging).
    pub fn enqueueResponse(*_, alloc: std.mem.Allocator, resp: DnsResponse): ProtoErr!void {
        if (_.canned_responses == null) {
            _.canned_responses = ManagedVec<DnsResponse>.init(alloc);
        }
        _.canned_responses.?.push(resp) catch return error.OutOfMemory;
    }

    /// Send a `DnsRequest` and receive a `DnsResponseStream`.
    pub fn sendMessage(*_, alloc: std.mem.Allocator, request: *DnsRequest): ProtoErr!DnsResponseStream {
        if (_.is_shutdown) {
            _.metrics.recordError();
            return error.Canceled;
        }
        request.prepareForSend(alloc);
        if (_.protocol.requiresZeroMessageId()) {
            request.setId(0);
        } else if (request.getId() == 0) {
            request.setId(_.next_id);
            _.next_id +%= 1;
            if (_.next_id == 0) { _.next_id = 1; }
        }
        request.incrementAttempt();

        const serial = request.toSerialMessage(alloc, _.remote_addr)?;
        _.metrics.recordSend(serial.len());
        if (_.sent_requests == null) {
            _.sent_requests = ManagedVec<SerialMessage>.init(alloc);
        }
        _.sent_requests.?.push(serial) catch {
            let tmp = serial;
            tmp.deinit(alloc);
            return error.OutOfMemory;
        };

        if (_.canned_responses != null && _.canned_responses.?.items.len > 0) {
            let resp = _.canned_responses.?.orderedRemove(0).?;
            _.metrics.recordResponse(resp.asBuffer().len, resp.isTruncated());
            return DnsResponseStream.fromSingle(alloc, resp);
        }

        // Default loopback synthesis: empty NoError response matching request
        let resp_msg = DnsMessage.responseFromRequest(alloc, &request.message)?;
        let resp = DnsResponse.fromMessage(alloc, resp_msg, _.remote_addr, _.protocol)?;
        _.metrics.recordResponse(resp.asBuffer().len, resp.isTruncated());
        return DnsResponseStream.fromSingle(alloc, resp);
    }
}

/// High-level client handle (`xfer::DnsHandle`) providing `lookup()` and `send()` over a `DnsRequestSender`.
pub struct DnsHandle {
    sender: DnsRequestSender;
    default_options: DnsRequestOptions = DnsRequestOptions.defaultOptions();
    next_query_id: u16 = 1;

    pub static fn init(sender: DnsRequestSender): DnsHandle {
        return DnsHandle {
            sender: sender,
        };
    }

    pub static fn withOptions(sender: DnsRequestSender, options: DnsRequestOptions): DnsHandle {
        return DnsHandle {
            sender: sender,
            default_options: options,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.sender.deinit(alloc);
    }

    pub fn senderMut(*_): *DnsRequestSender { return &_.sender; }
    pub fn isVerifyingDnssec(): bool { return _.default_options.edns_set_dnssec_ok; }
    pub fn getDefaultOptions(): DnsRequestOptions { return _.default_options; }
    pub fn setDefaultOptions(*_, opts: DnsRequestOptions) { _.default_options = opts; }

    /// Send an arbitrary `DnsRequest` and return its `DnsResponseStream`.
    pub fn send(*_, alloc: std.mem.Allocator, request: *DnsRequest): ProtoErr!DnsResponseStream {
        return _.sender.sendMessage(alloc, request);
    }

    /// Perform a standard DNS lookup for `(query, options)` and return the `DnsResponseStream`.
    pub fn lookup(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        options: DnsRequestOptions,
    ): ProtoErr!DnsResponseStream {
        const id = _.next_query_id;
        _.next_query_id +%= 1;
        if (_.next_query_id == 0) { _.next_query_id = 1; }
        let req = DnsRequest.fromQuery(alloc, id, query, options)?;
        defer req.deinit(alloc);
        return _.sender.sendMessage(alloc, *req);
    }

    /// Perform a DNS lookup and resolve the first `DnsResponse` directly.
    pub fn lookupFirst(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        options: DnsRequestOptions,
    ): ProtoErr!DnsResponse {
        let stream = _.lookup(alloc, query, options)?;
        defer stream.deinit(alloc);
        return stream.firstAnswer(alloc);
    }
}
