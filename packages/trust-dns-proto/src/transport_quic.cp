// Source: crates.io/trust-dns-proto@0.23.2 (src/quic/*)
// DNS-over-QUIC (DoQ, RFC 9250): DoqErrorCode, QuicConfig, QuicStream, QuicClientStream, QuicServer.
// Implements ALPN "doq", 2-byte big-endian length-prefix framing (RFC 9250 §4.2),
// mandatory DnsMessage ID = 0 enforcement (RFC 9250 §4.2.1), and 0-RTT safety rules (RFC 9250 §4.5).

import { bytesEq, readU16BE, writeU16BE } from "cap:bin";
import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { MAX_DNS_MESSAGE_SIZE, dupeBytes } from "./serialize_binary.cp";
import {
    DNS_HEADER_LEN,
    OpCode,
    peekMessageId,
    patchMessageId,
} from "./op_header.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DNS_PORT_QUIC,
    DnsAddr,
    Protocol,
    SerialMessage,
    DnsRequest,
    DnsResponse,
} from "./xfer_request.cp";
import {
    TCP_LENGTH_PREFIX_SIZE,
    encodeTcpFrame,
    decodeTcpFrame,
} from "./transport_tcp.cp";
import { validateSniHostname } from "./transport_tls.cp";

const std = @import("std");

/// Standard DoQ ALPN protocol token (RFC 9250 §3.1).
pub const DOQ_ALPN_PROTOCOL: []const u8 = "doq";
/// Standard DoQ UDP port (RFC 9250 §3.1).
pub const DOQ_DEFAULT_PORT: u16 = DNS_PORT_QUIC;
/// RFC 9250 §4.2 2-byte length prefix size.
pub const DOQ_LENGTH_PREFIX_SIZE: usize = TCP_LENGTH_PREFIX_SIZE;
/// Default QUIC idle timeout in milliseconds (30 seconds).
pub const DEFAULT_QUIC_IDLE_TIMEOUT_MS: u64 = 30000;
/// Default max concurrent bidirectional streams per QUIC connection.
pub const DEFAULT_QUIC_MAX_BIDI_STREAMS: u64 = 100;

// ============================================================================
// DoqErrorCode (RFC 9250 §4.3)
// ============================================================================

/// DNS-over-QUIC application error codes (RFC 9250 §4.3).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DoqErrorCode: u32 {
    /// 0x0: Graceful connection shutdown, no error.
    NoError = 0x0,
    /// 0x1: Implementation encountered an internal error.
    InternalError = 0x1,
    /// 0x2: Peer violated the DoQ protocol (e.g. non-zero message ID, bad framing).
    ProtocolError = 0x2,
    /// 0x3: Client cancelled an in-flight request.
    RequestCancelled = 0x3,
    /// 0x4: Server is experiencing excessive load.
    ExcessiveLoad = 0x4,
    /// 0x5: Unspecified error.
    UnspecifiedError = 0x5,
    /// 0x100: Malformed DNS frame.
    MalformedFrame = 0x100,
    /// 0xD098EA5E: Reserved / testing error code (RFC 9250 §4.3).
    ErrorReserved = 0xD098EA5E,

    pub static fn fromU32(code: u32): DoqErrorCode {
        return switch (code) {
            0x0 => DoqErrorCode.NoError,
            0x1 => DoqErrorCode.InternalError,
            0x2 => DoqErrorCode.ProtocolError,
            0x3 => DoqErrorCode.RequestCancelled,
            0x4 => DoqErrorCode.ExcessiveLoad,
            0x5 => DoqErrorCode.UnspecifiedError,
            0x100 => DoqErrorCode.MalformedFrame,
            0xD098EA5E => DoqErrorCode.ErrorReserved,
            else => DoqErrorCode.UnspecifiedError,
        };
    }

    pub fn toU32(): u32 {
        return @intFromEnum(_);
    }

    pub fn isError(): bool {
        return _ != DoqErrorCode.NoError;
    }

    pub fn isRetryable(): bool {
        return _ == DoqErrorCode.ExcessiveLoad || _ == DoqErrorCode.InternalError;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .NoError => "DOQ_NO_ERROR",
            .InternalError => "DOQ_INTERNAL_ERROR",
            .ProtocolError => "DOQ_PROTOCOL_ERROR",
            .RequestCancelled => "DOQ_REQUEST_CANCELLED",
            .ExcessiveLoad => "DOQ_EXCESSIVE_LOAD",
            .UnspecifiedError => "DOQ_UNSPECIFIED_ERROR",
            .MalformedFrame => "DOQ_MALFORMED_FRAME",
            .ErrorReserved => "DOQ_ERROR_RESERVED",
        };
    }
}

// ============================================================================
// QuicConfig (src/quic/quic_config.rs)
// ============================================================================

/// Configuration for DNS-over-QUIC clients and servers (mirrors `quic::QuicConfig`).
@[Copy, Clone, Debug]
pub struct QuicConfig {
    sni_name: [256]u8 = [0; 256];
    sni_len: usize = 0;
    alpn: [16]u8 = [0; 16];
    alpn_len: usize = 0;
    idle_timeout_ms: u64 = DEFAULT_QUIC_IDLE_TIMEOUT_MS;
    max_concurrent_bidi_streams: u64 = DEFAULT_QUIC_MAX_BIDI_STREAMS;
    max_udp_payload_size: u16 = 1200;
    enable_0rtt: bool = false;
    strict_zero_message_id: bool = true;

    pub static fn init(sni_name: []const u8): ProtoErr!QuicConfig {
        if (!validateSniHostname(sni_name)) {
            return error.InvalidName;
        }
        let cfg = QuicConfig {};
        let i: usize = 0;
        while (i < sni_name.len) {
            cfg.sni_name[i] = sni_name[i];
            i += 1;
        }
        cfg.sni_len = sni_name.len;
        i = 0;
        while (i < DOQ_ALPN_PROTOCOL.len) {
            cfg.alpn[i] = DOQ_ALPN_PROTOCOL[i];
            i += 1;
        }
        cfg.alpn_len = DOQ_ALPN_PROTOCOL.len;
        return cfg;
    }

    pub fn getSniName(*_): []const u8 { return _.sni_name[0.._.sni_len]; }
    pub fn getAlpn(*_): []const u8 { return _.alpn[0.._.alpn_len]; }
    pub fn getIdleTimeoutMs(): u64 { return _.idle_timeout_ms; }
    pub fn getMaxBidiStreams(): u64 { return _.max_concurrent_bidi_streams; }
    pub fn is0RttEnabled(): bool { return _.enable_0rtt; }
    pub fn isStrictZeroId(): bool { return _.strict_zero_message_id; }

    pub fn setIdleTimeoutMs(*_, ms: u64) { _.idle_timeout_ms = ms; }
    pub fn setMaxBidiStreams(*_, n: u64) { _.max_concurrent_bidi_streams = n; }
    pub fn setEnable0Rtt(*_, enabled: bool) { _.enable_0rtt = enabled; }
    pub fn setStrictZeroId(*_, strict: bool) { _.strict_zero_message_id = strict; }
}

/// Check whether a `DnsRequest` is safe to send in QUIC 0-RTT early data per RFC 9250 §4.5
/// (only standard idempotent `OpCode.Query` requests without dynamic updates are permitted).
pub fn isSafeForDoq0Rtt(request: *const DnsRequest): bool {
    const msg = &request.message;
    if (msg.getOpCode() != OpCode.Query) {
        return false;
    }
    if (q := msg.firstQuery()) {
        if (q.isZoneTransfer()) {
            return false;
        }
    }
    return true;
}

// ============================================================================
// QuicStream (Single Bidirectional DoQ Stream — RFC 9250 §4.2)
// ============================================================================

/// Lifecycle state of a single QUIC bidirectional DoQ stream.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum QuicStreamState: u8 {
    Open = 0,
    SendFin = 1,
    RecvFin = 2,
    Closed = 3,
    Reset = 4,

    pub fn isTerminal(): bool {
        return _ == QuicStreamState.Closed || _ == QuicStreamState.Reset;
    }
}

/// Single RFC 9250 bidirectional QUIC stream carrying one DNS query and its response(s).
/// Client-initiated bidirectional QUIC stream IDs follow `0, 4, 8, 12, ...` (`id % 4 == 0`).
pub struct QuicStream {
    stream_id: u64 = 0;
    state: QuicStreamState = QuicStreamState.Open;
    error_code: DoqErrorCode = DoqErrorCode.NoError;
    send_buf: ManagedVec<u8>? = null;
    recv_buf: ManagedVec<u8>? = null;
    send_fin: bool = false;
    recv_fin: bool = false;

    pub static fn init(stream_id: u64): QuicStream {
        return QuicStream {
            stream_id: stream_id,
            state: QuicStreamState.Open,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.send_buf != null) {
            _.send_buf.?.deinit();
            _.send_buf = null;
        }
        if (_.recv_buf != null) {
            _.recv_buf.?.deinit();
            _.recv_buf = null;
        }
        _.state = QuicStreamState.Closed;
    }

    pub fn getStreamId(): u64 { return _.stream_id; }
    pub fn getState(): QuicStreamState { return _.state; }
    pub fn getErrorCode(): DoqErrorCode { return _.error_code; }
    pub fn isClientInitiatedBidi(): bool { return (_.stream_id & 0x03) == 0; }
    pub fn isSendFin(): bool { return _.send_fin; }
    pub fn isRecvFin(): bool { return _.recv_fin; }
    pub fn sendBytes(): []const u8 {
        if (_.send_buf == null) { return &.{}; }
        return _.send_buf.?.items;
    }

    /// Encode and buffer a DNS wire message onto this QUIC stream with a 2-byte big-endian
    /// length prefix, enforcing RFC 9250 §4.2.1 (`message ID = 0`).
    pub fn writeDnsMessage(*_, alloc: std.mem.Allocator, dns_wire: []const u8): ProtoErr!void {
        if (_.state.isTerminal() || _.send_fin) {
            return error.Canceled;
        }
        if (dns_wire.len < DNS_HEADER_LEN || dns_wire.len > MAX_DNS_MESSAGE_SIZE) {
            _.reset(DoqErrorCode.MalformedFrame);
            return error.FormError;
        }
        let copy = dupeBytes(alloc, dns_wire)?;
        defer { unsafe { alloc.free(copy); } }
        // RFC 9250 §4.2.1: MUST set DnsMessage ID to 0
        * = patchMessageId(copy, 0)?;

        const framed = encodeTcpFrame(alloc, copy)?;
        defer { unsafe { alloc.free(framed); } }
        if (_.send_buf == null) {
            _.send_buf = ManagedVec<u8>.init(alloc);
        }
        _.send_buf.?.appendSlice(framed) catch return error.OutOfMemory;
    }

    /// Mark the send half of the QUIC stream as finished (FIN).
    pub fn finishSend(*_) {
        _.send_fin = true;
        _.state = if (_.recv_fin) QuicStreamState.Closed else QuicStreamState.SendFin;
    }

    /// Feed incoming QUIC stream bytes and optional FIN flag.
    pub fn feedRecvBytes(*_, alloc: std.mem.Allocator, chunk: []const u8, fin: bool): ProtoErr!void {
        if (_.state == QuicStreamState.Reset) {
            return error.Canceled;
        }
        if (chunk.len > 0) {
            if (_.recv_buf == null) {
                _.recv_buf = ManagedVec<u8>.init(alloc);
            }
            _.recv_buf.?.appendSlice(chunk) catch return error.OutOfMemory;
        }
        if (fin) {
            _.recv_fin = true;
            _.state = if (_.send_fin) QuicStreamState.Closed else QuicStreamState.RecvFin;
        }
    }

    /// Attempt to decode the next complete 2-byte length-prefixed DNS wire message from `recv_buf`.
    /// When `strict_zero_id` is true, validates RFC 9250 §4.2.1 (`ID == 0`), resetting with `ProtocolError` if violated.
    pub fn readDnsMessage(*_, alloc: std.mem.Allocator, strict_zero_id: bool): ProtoErr!(([]u8)?) {
        if (_.recv_buf == null) { return null; }
        const frame_opt = decodeTcpFrame(_.recv_buf.?.items) catch |e| {
            _.reset(DoqErrorCode.MalformedFrame);
            return e;
        };
        const frame = frame_opt orelse return null;

        if (frame.payload.len < DNS_HEADER_LEN) {
            _.reset(DoqErrorCode.MalformedFrame);
            return error.NotEnoughBytes;
        }
        if (strict_zero_id) {
            const msg_id = peekMessageId(frame.payload)?;
            if (msg_id != 0) {
                _.reset(DoqErrorCode.ProtocolError);
                return error.FormError;
            }
        }
        const out = dupeBytes(alloc, frame.payload)?;

        // Consume bytes from recv_buf
        const rem = _.recv_buf.?.items.len - frame.consumed;
        let i: usize = 0;
        while (i < rem) {
            _.recv_buf.?.items[i] = _.recv_buf.?.items[frame.consumed + i];
            i += 1;
        }
        _.recv_buf.?.truncate(rem);
        return out;
    }

    /// Reset this QUIC stream with an RFC 9250 application error code.
    pub fn reset(*_, code: DoqErrorCode) {
        _.error_code = code;
        _.state = QuicStreamState.Reset;
    }
}

// ============================================================================
// QuicClientStream & QuicServer (src/quic/quic_client_stream.rs, quic_server.rs)
// ============================================================================

/// Telemetry counters for DoQ client & server endpoints.
@[Copy, Clone, Debug]
pub struct QuicStreamStats {
    streams_opened: u64 = 0;
    streams_closed: u64 = 0;
    streams_reset: u64 = 0;
    queries_sent: u64 = 0;
    responses_received: u64 = 0;
    early_data_queries: u64 = 0;
    protocol_errors: u64 = 0;

    pub static fn zero(): QuicStreamStats {
        return QuicStreamStats {};
    }
}

/// Active DoQ client transaction mapping a QUIC `stream_id` to the caller's original DNS TXID.
pub struct ActiveDoqStream {
    stream: QuicStream;
    original_id: u16 = 0;
    used_0rtt: bool = false;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stream.deinit(alloc);
    }
}

/// Client-side DNS-over-QUIC connection & stream multiplexer (mirrors `quic::QuicClientStream`).
pub struct QuicClientStream {
    remote_addr: DnsAddr;
    config: QuicConfig;
    next_stream_id: u64 = 0;
    active: ManagedVec<ActiveDoqStream>? = null;
    closed: bool = false;
    close_error: DoqErrorCode = DoqErrorCode.NoError;
    stats: QuicStreamStats = QuicStreamStats.zero();

    pub static fn init(remote_addr: DnsAddr, config: QuicConfig): QuicClientStream {
        return QuicClientStream {
            remote_addr: remote_addr,
            config: config,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.active != null) {
            let i: usize = 0;
            while (i < _.active.?.items.len) {
                _.active.?.items[i].deinit(alloc);
                i += 1;
            }
            _.active.?.deinit();
            _.active = null;
        }
        _.closed = true;
    }

    pub fn getRemoteAddr(): DnsAddr { return _.remote_addr; }
    pub fn getStats(): QuicStreamStats { return _.stats; }
    pub fn activeStreamCount(): usize {
        if (_.active == null) { return 0; }
        return _.active.?.items.len;
    }
    pub fn isClosed(): bool { return _.closed; }

    /// Open a new client-initiated bidirectional QUIC stream (`0, 4, 8, ...`) for `request`,
    /// frame it with a 2-byte length prefix and `ID = 0`, and return the assigned `stream_id`.
    pub fn sendRequest(*_, alloc: std.mem.Allocator, request: *DnsRequest): ProtoErr!u64 {
        if (_.closed) {
            return error.Canceled;
        }
        if ((_.activeStreamCount() as u64) >= _.config.max_concurrent_bidi_streams) {
            return error.Busy;
        }
        request.prepareForSend(alloc);
        const orig_id = request.getId();
        const wire = request.message.toBytes(alloc)?;
        defer { unsafe { alloc.free(wire); } }

        const sid = _.next_stream_id;
        _.next_stream_id += 4; // RFC 9000 client-initiated bidirectional stream IDs

        let qs = QuicStream.init(sid);
        errdefer qs.deinit(alloc);
        qs.writeDnsMessage(alloc, wire)?;
        qs.finishSend();

        const use_0rtt = _.config.enable_0rtt && isSafeForDoq0Rtt(request);
        if (use_0rtt) {
            _.stats.early_data_queries += 1;
        }

        const entry = ActiveDoqStream {
            stream: qs,
            original_id: orig_id,
            used_0rtt: use_0rtt,
        };
        if (_.active == null) {
            _.active = ManagedVec<ActiveDoqStream>.init(alloc);
        }
        _.active.?.push(entry) catch {
            let tmp = entry;
            tmp.deinit(alloc);
            return error.OutOfMemory;
        };
        _.stats.streams_opened += 1;
        _.stats.queries_sent += 1;
        return sid;
    }

    /// Borrow the encoded send buffer for an active `stream_id`.
    pub fn getStreamSendBytes(*_, stream_id: u64): ([]const u8)? {
        if (_.active == null) { return null; }
        let i: usize = 0;
        while (i < _.active.?.items.len) {
            if (_.active.?.items[i].stream.getStreamId() == stream_id) {
                return _.active.?.items[i].stream.sendBytes();
            }
            i += 1;
        }
        return null;
    }

    /// Feed incoming framed response bytes for `stream_id` and decode the `DnsResponse`,
    /// restoring the caller's original transaction ID.
    pub fn receiveStreamBytes(
        *_,
        alloc: std.mem.Allocator,
        stream_id: u64,
        chunk: []const u8,
        fin: bool,
    ): ProtoErr!(DnsResponse?) {
        if (_.active == null) { return error.Canceled; }
        let idx_opt: usize? = null;
        let i: usize = 0;
        while (i < _.active.?.items.len) {
            if (_.active.?.items[i].stream.getStreamId() == stream_id) {
                idx_opt = i;
                break;
            }
            i += 1;
        }
        const idx = idx_opt orelse return error.Canceled;

        _.active.?.items[idx].stream.feedRecvBytes(alloc, chunk, fin)?;
        const wire_opt = _.active.?.items[idx].stream.readDnsMessage(alloc, _.config.strict_zero_message_id) catch |e| {
            _.stats.protocol_errors += 1;
            _.stats.streams_reset += 1;
            return e;
        };
        const wire = wire_opt orelse return null;
        defer { unsafe { alloc.free(wire); } }

        let resp = DnsResponse.fromBuffer(alloc, wire, _.remote_addr, Protocol.Quic)?;
        const orig_id = _.active.?.items[idx].original_id;
        resp.messageMut().setId(orig_id);

        _.stats.responses_received += 1;
        if (fin) {
            _.active.?.items[idx].deinit(alloc);
            * = _.active.?.orderedRemove(idx);
            _.stats.streams_closed += 1;
        }
        return resp;
    }

    /// Close the DoQ connection gracefully with an RFC 9250 application error code.
    pub fn closeWithError(*_, alloc: std.mem.Allocator, code: DoqErrorCode) {
        _.close_error = code;
        _.closed = true;
        if (_.active != null) {
            let i: usize = 0;
            while (i < _.active.?.items.len) {
                _.active.?.items[i].stream.reset(code);
                _.active.?.items[i].deinit(alloc);
                i += 1;
            }
            _.active.?.clearRetainingCapacity();
        }
    }
}

/// Server-side DNS-over-QUIC stream validator & framer (mirrors `quic::QuicServer`).
pub struct QuicServer {
    bind_addr: DnsAddr = DnsAddr.unspecifiedV4(DOQ_DEFAULT_PORT);
    strict_zero_id: bool = true;
    stats: QuicStreamStats = QuicStreamStats.zero();

    pub static fn init(bind_addr: DnsAddr): QuicServer {
        return QuicServer {
            bind_addr: bind_addr,
        };
    }

    pub fn getBindAddr(): DnsAddr { return _.bind_addr; }
    pub fn getStats(): QuicStreamStats { return _.stats; }

    /// Decode a framed DoQ query from `stream_bytes`, validating RFC 9250 §4.2.1 (`ID == 0`).
    pub fn decodeQueryStream(*_, alloc: std.mem.Allocator, stream_id: u64, stream_bytes: []const u8): ProtoErr!DnsMessage {
        let qs = QuicStream.init(stream_id);
        defer qs.deinit(alloc);
        qs.feedRecvBytes(alloc, stream_bytes, true)?;
        const wire_opt = qs.readDnsMessage(alloc, _.strict_zero_id) catch |e| {
            _.stats.protocol_errors += 1;
            return e;
        };
        const wire = wire_opt orelse return error.NotEnoughBytes;
        defer { unsafe { alloc.free(wire); } }
        const msg = DnsMessage.fromBytes(alloc, wire)?;
        _.stats.queries_sent += 1;
        return msg;
    }

    /// Encode a DNS response `DnsMessage` into a 2-byte length-prefixed DoQ stream payload with `ID = 0`.
    pub fn encodeResponseStream(*_, alloc: std.mem.Allocator, stream_id: u64, msg: *const DnsMessage): ProtoErr![]u8 {
        const wire = msg.toBytes(alloc)?;
        defer { unsafe { alloc.free(wire); } }
        let qs = QuicStream.init(stream_id);
        defer qs.deinit(alloc);
        qs.writeDnsMessage(alloc, wire)?;
        qs.finishSend();
        _.stats.responses_received += 1;
        return dupeBytes(alloc, qs.sendBytes());
    }
}
