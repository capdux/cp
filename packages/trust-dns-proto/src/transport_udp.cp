// Source: crates.io/trust-dns-proto@0.23.2 (src/udp/mod.rs, udp_stream.rs, udp_client_stream.rs)
// DNS-over-UDP transport (RFC 1035 §4.2.1, RFC 5452 source-port randomization, RFC 6891 EDNS0 sizing):
// BufDnsStreamHandle, NextRandomUdpSocket, UdpStream, UdpClientStream, UdpResponse,
// packet validation, TC=1 truncation handling, and server-side RRL rate-limiting.

import { bytesEq, readU16BE } from "cap:bin";
import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { DEFAULT_UDP_MAX_SIZE, MAX_DNS_MESSAGE_SIZE } from "./serialize_binary.cp";
import {
    DNS_HEADER_LEN,
    Header,
    ResponseCode,
    TransactionIdGenerator,
    peekMessageId,
    peekIsTruncated,
    peekIsResponse,
} from "./op_header.cp";
import { Query, Edns, DEFAULT_EDNS_PAYLOAD_SIZE } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DNS_PORT_UDP,
    DnsAddr,
    Protocol,
    SerialMessage,
    DnsRequestOptions,
    DnsRequest,
    DnsResponse,
    DnsResponseStream,
} from "./xfer_request.cp";

const std = @import("std");

/// Minimum RFC 1035 UDP DNS payload size (512 bytes).
pub const UDP_MIN_PAYLOAD_SIZE: usize = 512;
/// Recommended EDNS0 UDP payload size avoiding IPv4/IPv6 fragmentation (1232 bytes).
pub const UDP_DEFAULT_EDNS_SIZE: usize = 1232;
/// Maximum UDP DNS datagram buffer size (4096 bytes typical upper bound).
pub const UDP_MAX_BUFFER_SIZE: usize = 4096;
/// Default UDP query timeout in milliseconds (5 seconds).
pub const DEFAULT_UDP_TIMEOUT_MS: u64 = 5000;
/// IANA dynamic/ephemeral port range lower bound (RFC 6335).
pub const EPHEMERAL_PORT_MIN: u16 = 49152;
/// IANA dynamic/ephemeral port range upper bound (RFC 6335).
pub const EPHEMERAL_PORT_MAX: u16 = 65535;
/// Linux extended ephemeral port range lower bound.
pub const EXTENDED_EPHEMERAL_PORT_MIN: u16 = 32768;
/// Default outbound queue capacity for `BufDnsStreamHandle`.
pub const DEFAULT_STREAM_HANDLE_CAPACITY: usize = 256;

// ============================================================================
// BufDnsStreamHandle (Bounded Outbound SerialMessage Queue)
// ============================================================================

/// Buffered outbound handle for enqueueing `SerialMessage`s onto a transport stream
/// (mirrors `xfer::BufDnsStreamHandle`).
pub struct BufDnsStreamHandle {
    remote_addr: DnsAddr = DnsAddr.localhostV4(DNS_PORT_UDP);
    max_capacity: usize = DEFAULT_STREAM_HANDLE_CAPACITY;
    closed: bool = false;
    queue: ManagedVec<SerialMessage>? = null;
    total_enqueued: u64 = 0;
    total_dropped: u64 = 0;

    pub static fn init(remote_addr: DnsAddr): BufDnsStreamHandle {
        return BufDnsStreamHandle {
            remote_addr: remote_addr,
        };
    }

    pub static fn withCapacity(remote_addr: DnsAddr, capacity: usize): BufDnsStreamHandle {
        return BufDnsStreamHandle {
            remote_addr: remote_addr,
            max_capacity: if (capacity == 0) DEFAULT_STREAM_HANDLE_CAPACITY else capacity,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.queue != null) {
            let i: usize = 0;
            while (i < _.queue.?.items.len) {
                _.queue.?.items[i].deinit(alloc);
                i += 1;
            }
            _.queue.?.deinit();
            _.queue = null;
        }
        _.closed = true;
    }

    pub fn getRemoteAddr(): DnsAddr { return _.remote_addr; }
    pub fn len(): usize {
        if (_.queue == null) { return 0; }
        return _.queue.?.items.len;
    }
    pub fn isEmpty(): bool { return _.len() == 0; }
    pub fn isClosed(): bool { return _.closed; }
    pub fn totalEnqueued(): u64 { return _.total_enqueued; }
    pub fn totalDropped(): u64 { return _.total_dropped; }

    pub fn close(*_) {
        _.closed = true;
    }

    /// Enqueue a `SerialMessage` for transmission.
    pub fn send(*_, alloc: std.mem.Allocator, msg: SerialMessage): ProtoErr!void {
        let owned = SerialMessage { message: msg.message, owned: msg.owned, addr: msg.addr };
        if (_.closed) {
            owned.deinit(alloc);
            _.total_dropped += 1;
            return error.Canceled;
        }
        if (_.len() >= _.max_capacity) {
            owned.deinit(alloc);
            _.total_dropped += 1;
            return error.Busy;
        }
        if (_.queue == null) {
            _.queue = ManagedVec<SerialMessage>.init(alloc);
        }
        _.queue.?.push(owned) catch {
            owned.deinit(alloc);
            _.total_dropped += 1;
            return error.OutOfMemory;
        };
        _.total_enqueued += 1;
    }

    /// Pop the next `SerialMessage` from the FIFO queue.
    pub fn tryRecv(*_): SerialMessage? {
        if (_.queue == null || _.queue.?.items.len == 0) {
            return null;
        }
        return _.queue.?.orderedRemove(0);
    }
}

// ============================================================================
// NextRandomUdpSocket (RFC 5452 Ephemeral Source Port Randomization)
// ============================================================================

/// Ephemeral port range configuration for RFC 5452 source-port randomization.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EphemeralPortRange {
    min_port: u16 = EPHEMERAL_PORT_MIN;
    max_port: u16 = EPHEMERAL_PORT_MAX;

    pub static fn iana(): EphemeralPortRange {
        return EphemeralPortRange {
            min_port: EPHEMERAL_PORT_MIN,
            max_port: EPHEMERAL_PORT_MAX,
        };
    }

    pub static fn extended(): EphemeralPortRange {
        return EphemeralPortRange {
            min_port: EXTENDED_EPHEMERAL_PORT_MIN,
            max_port: EPHEMERAL_PORT_MAX,
        };
    }

    pub static fn custom(min_p: u16, max_p: u16): ProtoErr!EphemeralPortRange {
        if (min_p < 1024 || max_p < min_p) {
            return error.FormError;
        }
        return EphemeralPortRange {
            min_port: min_p,
            max_port: max_p,
        };
    }

    pub fn span(): u32 {
        return (_.max_port as u32) - (_.min_port as u32) + 1;
    }

    pub fn contains(port: u16): bool {
        return port >= _.min_port && port <= _.max_port;
    }
}

/// Checks whether a port is on the RFC 6056 / well-known service avoidance list
/// (e.g. DNS 53, mDNS 5353, NTP 123, syslog 514, ephemeral reserved ports).
pub fn isAvoidedSourcePort(port: u16): bool {
    if (port < 1024) { return true; }
    return port == 5353
        || port == 5355
        || port == 1900
        || port == 4500
        || port == 5060
        || port == 5061
        || port == 50000;
}

/// Source-port randomizer & local UDP bind address selector (mirrors `udp::NextRandomUdpSocket`).
/// Selects randomized ephemeral UDP ports to mitigate Kaminsky-style cache poisoning (RFC 5452).
pub struct NextRandomUdpSocket {
    bind_ip: DnsAddr = DnsAddr.unspecifiedV4(0);
    port_range: EphemeralPortRange = EphemeralPortRange.iana();
    prng: TransactionIdGenerator = TransactionIdGenerator.init(0x94D049BB133111EB);
    avoid_ports: [16]u16 = [0; 16];
    avoid_count: usize = 0;
    allocations_total: u64 = 0;
    retries_total: u64 = 0;

    pub static fn init(bind_ip: DnsAddr, seed: u64): NextRandomUdpSocket {
        return NextRandomUdpSocket {
            bind_ip: bind_ip,
            port_range: EphemeralPortRange.iana(),
            prng: TransactionIdGenerator.init(seed),
        };
    }

    pub static fn withRange(
        bind_ip: DnsAddr,
        port_range: EphemeralPortRange,
        seed: u64,
    ): NextRandomUdpSocket {
        return NextRandomUdpSocket {
            bind_ip: bind_ip,
            port_range: port_range,
            prng: TransactionIdGenerator.init(seed),
        };
    }

    /// Add a specific local port to the avoidance list (e.g. already bound port).
    pub fn addAvoidPort(*_, port: u16): bool {
        if (_.avoid_count >= 16) {
            return false;
        }
        _.avoid_ports[_.avoid_count] = port;
        _.avoid_count += 1;
        return true;
    }

    fn isCustomAvoided(port: u16): bool {
        let i: usize = 0;
        while (i < _.avoid_count) {
            if (_.avoid_ports[i] == port) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Generate the next randomized local bind `DnsAddr` with an ephemeral port.
    pub fn nextBindAddr(*_): ProtoErr!DnsAddr {
        const span = _.port_range.span();
        if (span == 0) {
            return error.FormError;
        }
        let attempt: usize = 0;
        while (attempt < 64) {
            const raw = _.prng.nextId() as u32;
            const candidate: u16 = ((_.port_range.min_port as u32) + (raw % span)) as u16;
            if (!isAvoidedSourcePort(candidate) && !_.isCustomAvoided(candidate)) {
                let addr = _.bind_ip;
                addr.setPort(candidate);
                _.allocations_total += 1;
                return addr;
            }
            _.retries_total += 1;
            attempt += 1;
        }
        return error.Busy;
    }

    pub fn getAllocationsTotal(): u64 { return _.allocations_total; }
    pub fn getRetriesTotal(): u64 { return _.retries_total; }
}

// ============================================================================
// UdpSocketConfig & UdpPacketValidation (RFC 5452 Response Verification)
// ============================================================================

/// Configuration for UDP DNS streams and clients.
@[Copy, Clone, Debug]
pub struct UdpSocketConfig {
    bind_addr: DnsAddr = DnsAddr.unspecifiedV4(0);
    max_payload_size: usize = UDP_DEFAULT_EDNS_SIZE;
    timeout_ms: u64 = DEFAULT_UDP_TIMEOUT_MS;
    randomize_source_port: bool = true;
    strict_source_addr_check: bool = true;
    strict_query_echo_check: bool = true;
    avoid_local_udp_ports: bool = true;

    pub static fn defaultConfig(): UdpSocketConfig {
        return UdpSocketConfig {};
    }

    pub static fn withTimeout(timeout_ms: u64): UdpSocketConfig {
        return UdpSocketConfig {
            timeout_ms: timeout_ms,
        };
    }

    pub static fn withMaxPayload(max_payload: usize): UdpSocketConfig {
        const clamped = if (max_payload < UDP_MIN_PAYLOAD_SIZE)
            UDP_MIN_PAYLOAD_SIZE
        else if (max_payload > MAX_DNS_MESSAGE_SIZE)
            MAX_DNS_MESSAGE_SIZE
        else
            max_payload;
        return UdpSocketConfig {
            max_payload_size: clamped,
        };
    }
}

/// Outcome of validating an incoming UDP DNS response packet against an expected query (RFC 5452).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UdpValidationStatus: u8 {
    Valid = 0,
    TooShort = 1,
    SourceAddrMismatch = 2,
    NotAResponse = 3,
    TransactionIdMismatch = 4,
    QuestionMismatch = 5,
    Truncated = 6,
    DecodeFailed = 7,

    pub fn isAcceptable(): bool {
        return _ == UdpValidationStatus.Valid || _ == UdpValidationStatus.Truncated;
    }

    pub fn requiresTcpFallback(): bool {
        return _ == UdpValidationStatus.Truncated;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Valid => "Valid",
            .TooShort => "TooShort",
            .SourceAddrMismatch => "SourceAddrMismatch",
            .NotAResponse => "NotAResponse",
            .TransactionIdMismatch => "TransactionIdMismatch",
            .QuestionMismatch => "QuestionMismatch",
            .Truncated => "Truncated",
            .DecodeFailed => "DecodeFailed",
        };
    }
}

/// Validate a raw incoming UDP datagram against the expected peer address, TXID, and question.
pub fn validateUdpResponsePacket(
    alloc: std.mem.Allocator,
    serial: *const SerialMessage,
    expected_peer: DnsAddr,
    expected_id: u16,
    expected_query: Query?,
    strict_source_check: bool,
    strict_query_check: bool,
): UdpValidationStatus {
    if (serial.len() < DNS_HEADER_LEN) {
        return UdpValidationStatus.TooShort;
    }
    if (strict_source_check && !serial.getAddr().equals(expected_peer)) {
        return UdpValidationStatus.SourceAddrMismatch;
    }
    const is_resp = serial.isResponse() catch return UdpValidationStatus.DecodeFailed;
    if (!is_resp) {
        return UdpValidationStatus.NotAResponse;
    }
    const rx_id = serial.peekId() catch return UdpValidationStatus.DecodeFailed;
    if (rx_id != expected_id) {
        return UdpValidationStatus.TransactionIdMismatch;
    }

    if (strict_query_check) {
        if (exp_q := expected_query) {
            let msg = serial.toMessage(alloc) catch return UdpValidationStatus.DecodeFailed;
            defer msg.deinit(alloc);
            if (got_q := msg.firstQuery()) {
                if (!got_q.equals(exp_q)) {
                    return UdpValidationStatus.QuestionMismatch;
                }
            } else {
                return UdpValidationStatus.QuestionMismatch;
            }
        }
    }

    const tc = serial.isTruncated() catch false;
    if (tc) {
        return UdpValidationStatus.Truncated;
    }
    return UdpValidationStatus.Valid;
}

// ============================================================================
// UdpResponse & UdpStreamStats
// ============================================================================

/// Completed UDP DNS response carrier (mirrors `udp::UdpResponse`).
pub struct UdpResponse {
    response: DnsResponse;
    local_bind_addr: DnsAddr = DnsAddr.unspecifiedV4(0);
    validation_status: UdpValidationStatus = UdpValidationStatus.Valid;
    truncated_fallback_recommended: bool = false;

    pub static fn init(
        response: DnsResponse,
        local_bind_addr: DnsAddr,
        validation_status: UdpValidationStatus,
    ): UdpResponse {
        return UdpResponse {
            response: response,
            local_bind_addr: local_bind_addr,
            validation_status: validation_status,
            truncated_fallback_recommended: response.isTruncated(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.response.deinit(alloc);
    }

    pub fn getResponse(*_): *const DnsResponse { return &_.response; }
    pub fn responseMut(*_): *DnsResponse { return &_.response; }
    pub fn getLocalBindAddr(): DnsAddr { return _.local_bind_addr; }
    pub fn getValidationStatus(): UdpValidationStatus { return _.validation_status; }
    pub fn shouldFallbackToTcp(): bool { return _.truncated_fallback_recommended; }
}

/// Telemetry counters for UDP streams and clients.
@[Copy, Clone, Debug]
pub struct UdpStreamStats {
    datagrams_sent: u64 = 0;
    datagrams_received: u64 = 0;
    bytes_sent: u64 = 0;
    bytes_received: u64 = 0;
    truncated_received: u64 = 0;
    validation_rejections: u64 = 0;
    timeouts: u64 = 0;
    oversize_drops: u64 = 0;

    pub static fn zero(): UdpStreamStats {
        return UdpStreamStats {};
    }
}

// ============================================================================
// UdpStream (Bidirectional Datagram Stream)
// ============================================================================

/// Bidirectional UDP DNS stream managing outbound and inbound `SerialMessage` queues
/// (mirrors `udp::UdpStream`).
pub struct UdpStream {
    local_addr: DnsAddr = DnsAddr.unspecifiedV4(0);
    remote_addr: DnsAddr = DnsAddr.localhostV4(DNS_PORT_UDP);
    max_datagram_size: usize = UDP_MAX_BUFFER_SIZE;
    outbound: BufDnsStreamHandle;
    inbound: ManagedVec<SerialMessage>? = null;
    closed: bool = false;
    stats: UdpStreamStats = UdpStreamStats.zero();

    pub static fn init(local_addr: DnsAddr, remote_addr: DnsAddr): UdpStream {
        return UdpStream {
            local_addr: local_addr,
            remote_addr: remote_addr,
            outbound: BufDnsStreamHandle.init(remote_addr),
        };
    }

    pub static fn withMaxSize(
        local_addr: DnsAddr,
        remote_addr: DnsAddr,
        max_datagram_size: usize,
    ): UdpStream {
        return UdpStream {
            local_addr: local_addr,
            remote_addr: remote_addr,
            max_datagram_size: if (max_datagram_size < UDP_MIN_PAYLOAD_SIZE) UDP_MIN_PAYLOAD_SIZE else max_datagram_size,
            outbound: BufDnsStreamHandle.init(remote_addr),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.outbound.deinit(alloc);
        if (_.inbound != null) {
            let i: usize = 0;
            while (i < _.inbound.?.items.len) {
                _.inbound.?.items[i].deinit(alloc);
                i += 1;
            }
            _.inbound.?.deinit();
            _.inbound = null;
        }
        _.closed = true;
    }

    pub fn getLocalAddr(): DnsAddr { return _.local_addr; }
    pub fn getRemoteAddr(): DnsAddr { return _.remote_addr; }
    pub fn getStats(): UdpStreamStats { return _.stats; }
    pub fn isClosed(): bool { return _.closed; }
    pub fn outboundPending(): usize { return _.outbound.len(); }
    pub fn inboundPending(): usize {
        if (_.inbound == null) { return 0; }
        return _.inbound.?.items.len;
    }

    pub fn close(*_) {
        _.closed = true;
        _.outbound.close();
    }

    /// Queue an outgoing DNS datagram, enforcing `max_datagram_size`.
    pub fn enqueueSend(*_, alloc: std.mem.Allocator, msg: SerialMessage): ProtoErr!void {
        let owned = SerialMessage { message: msg.message, owned: msg.owned, addr: msg.addr };
        if (_.closed) {
            owned.deinit(alloc);
            return error.Canceled;
        }
        if (owned.len() > _.max_datagram_size) {
            owned.deinit(alloc);
            _.stats.oversize_drops += 1;
            return error.MaxBufferSizeExceeded;
        }
        const n = owned.len();
        _.outbound.send(alloc, owned)?;
        _.stats.datagrams_sent += 1;
        _.stats.bytes_sent += n as u64;
    }

    /// Pop the next outbound datagram to write to the OS UDP socket.
    pub fn pollOutbound(*_): SerialMessage? {
        return _.outbound.tryRecv();
    }

    /// Feed an inbound datagram received from the OS UDP socket into the stream.
    pub fn feedInbound(*_, alloc: std.mem.Allocator, msg: SerialMessage): ProtoErr!void {
        let owned = SerialMessage { message: msg.message, owned: msg.owned, addr: msg.addr };
        if (_.closed) {
            owned.deinit(alloc);
            return error.Canceled;
        }
        const n = owned.len();
        const is_tc = owned.isTruncated() catch false;
        if (_.inbound == null) {
            _.inbound = ManagedVec<SerialMessage>.init(alloc);
        }
        _.inbound.?.push(owned) catch {
            owned.deinit(alloc);
            return error.OutOfMemory;
        };
        _.stats.datagrams_received += 1;
        _.stats.bytes_received += n as u64;
        if (is_tc) {
            _.stats.truncated_received += 1;
        }
    }

    /// Pop the next inbound datagram from the stream.
    pub fn pollInbound(*_): SerialMessage? {
        if (_.inbound == null || _.inbound.?.items.len == 0) {
            return null;
        }
        return _.inbound.?.orderedRemove(0);
    }
}

// ============================================================================
// UdpClientStream (Per-Query Source-Port Randomized UDP Client)
// ============================================================================

/// Active UDP query transaction tracking expected peer, local ephemeral port, TXID, and deadline.
pub struct PendingUdpTransaction {
    txid: u16 = 0;
    local_addr: DnsAddr = DnsAddr.unspecifiedV4(0);
    remote_addr: DnsAddr = DnsAddr.localhostV4(DNS_PORT_UDP);
    original_query: Query? = null;
    started_at_ms: u64 = 0;
    deadline_ms: u64 = 0;
    completed: bool = false;

    pub fn isTimedOut(now_ms: u64): bool {
        return !_.completed && now_ms >= _.deadline_ms;
    }
}

/// Client-side DNS-over-UDP transport (mirrors `udp::UdpClientStream`).
/// Allocates a fresh randomized ephemeral source port and 16-bit TXID per query,
/// validates incoming responses per RFC 5452, and surfaces TC=1 truncation for TCP fallback.
pub struct UdpClientStream {
    name_server: DnsAddr;
    config: UdpSocketConfig = UdpSocketConfig.defaultConfig();
    port_randomizer: NextRandomUdpSocket;
    txid_gen: TransactionIdGenerator = TransactionIdGenerator.init(0x2545F4914F6CDD1D);
    pending: ManagedVec<PendingUdpTransaction>? = null;
    outgoing_packets: ManagedVec<SerialMessage>? = null;
    stats: UdpStreamStats = UdpStreamStats.zero();
    is_shutdown: bool = false;

    pub static fn init(name_server: DnsAddr): UdpClientStream {
        const bind_ip = if (name_server.isV6()) DnsAddr.unspecifiedV6(0) else DnsAddr.unspecifiedV4(0);
        return UdpClientStream {
            name_server: name_server,
            config: UdpSocketConfig.defaultConfig(),
            port_randomizer: NextRandomUdpSocket.init(bind_ip, 0x9E3779B97F4A7C15),
        };
    }

    pub static fn withConfig(name_server: DnsAddr, config: UdpSocketConfig, seed: u64): UdpClientStream {
        return UdpClientStream {
            name_server: name_server,
            config: config,
            port_randomizer: NextRandomUdpSocket.init(config.bind_addr, seed),
            txid_gen: TransactionIdGenerator.init(seed ^ 0xBF58476D1CE4E5B9),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.pending != null) {
            _.pending.?.deinit();
            _.pending = null;
        }
        if (_.outgoing_packets != null) {
            let i: usize = 0;
            while (i < _.outgoing_packets.?.items.len) {
                _.outgoing_packets.?.items[i].deinit(alloc);
                i += 1;
            }
            _.outgoing_packets.?.deinit();
            _.outgoing_packets = null;
        }
        _.is_shutdown = true;
    }

    pub fn getNameServer(): DnsAddr { return _.name_server; }
    pub fn getConfig(): UdpSocketConfig { return _.config; }
    pub fn getStats(): UdpStreamStats { return _.stats; }
    pub fn pendingCount(): usize {
        if (_.pending == null) { return 0; }
        return _.pending.?.items.len;
    }
    pub fn outgoingCount(): usize {
        if (_.outgoing_packets == null) { return 0; }
        return _.outgoing_packets.?.items.len;
    }
    pub fn isShutdown(): bool { return _.is_shutdown; }

    pub fn shutdown(*_) {
        _.is_shutdown = true;
        if (_.pending != null) {
            _.pending.?.clearRetainingCapacity();
        }
    }

    /// Prepare and enqueue a `DnsRequest` for UDP transmission.
    /// Assigns a fresh randomized TXID & ephemeral local bind address, returning the TXID.
    pub fn sendMessage(
        *_,
        alloc: std.mem.Allocator,
        request: *DnsRequest,
        now_ms: u64,
    ): ProtoErr!u16 {
        if (_.is_shutdown) {
            return error.Canceled;
        }
        request.prepareForSend(alloc);
        const txid = _.txid_gen.nextNonZeroId();
        request.setId(txid);

        const local_addr = if (_.config.randomize_source_port)
            _.port_randomizer.nextBindAddr()?
        else
            _.config.bind_addr;

        let serial = request.toSerialMessage(alloc, _.name_server)?;
        if (serial.len() > _.config.max_payload_size) {
            serial.deinit(alloc);
            _.stats.oversize_drops += 1;
            return error.MaxBufferSizeExceeded;
        }
        const pkt_len = serial.len();
        if (_.outgoing_packets == null) {
            _.outgoing_packets = ManagedVec<SerialMessage>.init(alloc);
        }
        _.outgoing_packets.?.push(serial) catch {
            serial.deinit(alloc);
            return error.OutOfMemory;
        };

        const tx = PendingUdpTransaction {
            txid: txid,
            local_addr: local_addr,
            remote_addr: _.name_server,
            original_query: request.getOriginalQuery(),
            started_at_ms: now_ms,
            deadline_ms: now_ms + _.config.timeout_ms,
            completed: false,
        };
        if (_.pending == null) {
            _.pending = ManagedVec<PendingUdpTransaction>.init(alloc);
        }
        _.pending.?.push(tx) catch return error.OutOfMemory;

        _.stats.datagrams_sent += 1;
        _.stats.bytes_sent += pkt_len as u64;
        return txid;
    }

    /// Pop the next encoded UDP datagram ready to transmit on the socket.
    pub fn popOutgoing(*_): SerialMessage? {
        if (_.outgoing_packets == null || _.outgoing_packets.?.items.len == 0) {
            return null;
        }
        return _.outgoing_packets.?.orderedRemove(0);
    }

    /// Process an incoming UDP datagram, matching and validating it against pending transactions.
    /// Returns a `UdpResponse` if matched and valid (including `Truncated`), or `null` if rejected.
    pub fn receiveDatagram(
        *_,
        alloc: std.mem.Allocator,
        serial: *const SerialMessage,
    ): ProtoErr!(UdpResponse?) {
        _.stats.datagrams_received += 1;
        _.stats.bytes_received += serial.len() as u64;

        const rx_id = serial.peekId() catch {
            _.stats.validation_rejections += 1;
            return null;
        };

        if (_.pending == null) {
            _.stats.validation_rejections += 1;
            return null;
        }
        let match_idx: usize? = null;
        let i: usize = 0;
        while (i < _.pending.?.items.len) {
            if (_.pending.?.items[i].txid == rx_id && !_.pending.?.items[i].completed) {
                match_idx = i;
                break;
            }
            i += 1;
        }
        const idx = match_idx orelse {
            _.stats.validation_rejections += 1;
            return null;
        };

        const tx = _.pending.?.items[idx];
        const status = validateUdpResponsePacket(
            alloc,
            serial,
            tx.remote_addr,
            tx.txid,
            tx.original_query,
            _.config.strict_source_addr_check,
            _.config.strict_query_echo_check,
        );
        if (!status.isAcceptable()) {
            _.stats.validation_rejections += 1;
            return null;
        }
        if (status == UdpValidationStatus.Truncated) {
            _.stats.truncated_received += 1;
        }

        const resp = DnsResponse.fromSerialMessage(alloc, serial, Protocol.Udp)?;

        // Remove completed transaction
        * = _.pending.?.orderedRemove(idx);

        return UdpResponse.init(resp, tx.local_addr, status);
    }

    /// Expire timed-out pending UDP transactions at `now_ms`. Returns count expired.
    pub fn expireTimeouts(*_, now_ms: u64): usize {
        if (_.pending == null) { return 0; }
        let expired: usize = 0;
        let i: usize = 0;
        while (i < _.pending.?.items.len) {
            if (_.pending.?.items[i].isTimedOut(now_ms)) {
                * = _.pending.?.orderedRemove(i);
                _.stats.timeouts += 1;
                expired += 1;
            } else {
                i += 1;
            }
        }
        return expired;
    }
}

// ============================================================================
// Server-Side UDP Payload Sizing & Response Rate Limiting (RRL)
// ============================================================================

/// Determine the safe UDP response byte budget given an incoming query's EDNS0 payload size
/// and the server's configured upper bound.
pub fn negotiateUdpResponseLimit(request_msg: *const DnsMessage, server_max_payload: usize): usize {
    const client_max = request_msg.maxPayload() as usize;
    const clamped_client = if (client_max < UDP_MIN_PAYLOAD_SIZE) UDP_MIN_PAYLOAD_SIZE else client_max;
    return if (clamped_client < server_max_payload) clamped_client else server_max_payload;
}

/// Encode a server response `DnsMessage` respecting the negotiated UDP payload limit.
/// Automatically sets the `TC=1` truncation bit if the response exceeds the budget.
pub fn encodeUdpServerResponse(
    alloc: std.mem.Allocator,
    request_msg: *const DnsMessage,
    response_msg: *const DnsMessage,
    client_addr: DnsAddr,
    server_max_payload: usize,
): ProtoErr!SerialMessage {
    const budget = negotiateUdpResponseLimit(request_msg, server_max_payload);
    return SerialMessage.fromMessageWithMaxSize(alloc, response_msg, budget, client_addr);
}

/// Per-client-prefix token bucket entry for DNS Response Rate Limiting (RRL, RFC 8020 / Vixie-Schryver).
@[Copy, Clone, Debug]
pub struct RrlBucket {
    prefix_key: u32 = 0;
    tokens: i32 = 0;
    last_refill_sec: u64 = 0;
    slip_counter: u32 = 0;
}

/// Action decided by the DNS Response Rate Limiter (RRL).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RrlAction: u8 {
    Allow = 0,
    /// Respond with TC=1 truncated empty answer so legitimate clients retry over TCP.
    SlipTruncated = 1,
    /// Silently drop the response to prevent reflection amplification.
    Drop = 2,
}

/// Lightweight fixed-table DNS Response Rate Limiter (RRL) for UDP authoritative servers.
pub struct UdpRateLimiter {
    responses_per_sec: i32 = 20;
    window_max_tokens: i32 = 40;
    slip_ratio: u32 = 2;
    buckets: [64]RrlBucket = [RrlBucket {}; 64];

    pub static fn init(responses_per_sec: i32, slip_ratio: u32): UdpRateLimiter {
        const rps = if (responses_per_sec <= 0) 5 else responses_per_sec;
        return UdpRateLimiter {
            responses_per_sec: rps,
            window_max_tokens: rps * 2,
            slip_ratio: slip_ratio,
        };
    }

    /// Compute /24 IPv4 prefix key (or top 32 bits of IPv6).
    fn prefixKey(addr: DnsAddr): u32 {
        if (addr.isV4()) {
            const b = addr.v4Bytes();
            return ((b[0] as u32) << 24) | ((b[1] as u32) << 16) | ((b[2] as u32) << 8);
        }
        const v6 = addr.v6Bytes();
        return ((v6[0] as u32) << 24) | ((v6[1] as u32) << 16) | ((v6[2] as u32) << 8) | (v6[3] as u32);
    }

    /// Evaluate whether a UDP response to `client_addr` at `now_sec` should be allowed, slipped, or dropped.
    pub fn evaluate(*_, client_addr: DnsAddr, now_sec: u64): RrlAction {
        const key = _.prefixKey(client_addr);
        const slot: usize = (key % 64) as usize;
        let b = &_.buckets[slot];

        if (b.prefix_key != key || b.last_refill_sec == 0) {
            b.prefix_key = key;
            b.tokens = _.window_max_tokens - 1;
            b.last_refill_sec = now_sec;
            b.slip_counter = 0;
            return RrlAction.Allow;
        }

        if (now_sec > b.last_refill_sec) {
            const elapsed = now_sec - b.last_refill_sec;
            const add: i64 = (elapsed as i64) * (_.responses_per_sec as i64);
            let next_tokens: i64 = (b.tokens as i64) + add;
            if (next_tokens > (_.window_max_tokens as i64)) {
                next_tokens = _.window_max_tokens as i64;
            }
            b.tokens = next_tokens as i32;
            b.last_refill_sec = now_sec;
        }

        if (b.tokens > 0) {
            b.tokens -= 1;
            return RrlAction.Allow;
        }

        if (_.slip_ratio > 0) {
            b.slip_counter +%= 1;
            if ((b.slip_counter % _.slip_ratio) == 0) {
                return RrlAction.SlipTruncated;
            }
        }
        return RrlAction.Drop;
    }
}
