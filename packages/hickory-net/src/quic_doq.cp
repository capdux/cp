// DNS over QUIC (RFC 9250 DoQ) stream framing, client builder, and server abstractions (src/quic/*).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { DnsNetErr, DoqErrorCode } from "./error.cp";
import { SocketAddr } from "./runtime.cp";
import { DnsMessage, writeU16Be, readU16Be } from "./wire_dns.cp";

pub const ALPN_DOQ: []const u8 = "doq";
pub const DOQ_DEFAULT_PORT: u16 = 853;

/// RFC 9250 Section 4.2: Each DoQ query/response is framed with a 2-byte big-endian
/// length prefix, and queries MUST set DNS Message ID to 0.
pub fn encodeDoqMessage(alloc: std.mem.Allocator, msg: *const DnsMessage, enforce_zero_id: bool): ([]u8)! {
    let clone = msg.clone(alloc)?;
    defer clone.deinit(alloc);
    if (enforce_zero_id) clone.header.id = 0;

    const wire = clone.toBytes(alloc)?;
    defer { unsafe { alloc.free(wire); } }
    if (wire.len > 65535) return DnsNetErr.DoqProtocolError;

    let out = OwnedBytes.init(alloc);
    writeU16Be(&out, alloc, @intCast(wire.len))?;
    out.appendSlice(wire)?;
    return out.toOwnedSlice();
}

/// Decode a single RFC 9250 2-byte length-prefixed DoQ frame.
pub fn decodeDoqMessage(alloc: std.mem.Allocator, frame: []const u8): DnsMessage! {
    if (frame.len < 2) return DnsNetErr.DoqProtocolError;
    const expected_len: usize = readU16Be(frame, 0);
    if (frame.len < 2 + expected_len) return DnsNetErr.MessageTooShort;
    return DnsMessage.fromBytes(alloc, frame[2 .. 2 + expected_len]);
}

/// Bidirectional QUIC stream wrapper for DoQ (src/quic/quic_stream.rs `QuicStream`).
pub struct QuicDnsStream {
    stream_id: u64 = 0,
    peer_addr: SocketAddr,
    reset_code: DoqErrorCode? = null,
    stopped_code: DoqErrorCode? = null,
    finished_send: bool = false,
    send_buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),

    pub static fn init(stream_id: u64, peer_addr: SocketAddr): QuicDnsStream {
        return QuicDnsStream{ stream_id: stream_id, peer_addr: peer_addr };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.send_buf.deinit();
    }

    pub fn sendQuery(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): !void {
        if (_.reset_code != null) return DnsNetErr.DoqProtocolError;
        const frame = encodeDoqMessage(alloc, msg, true)?;
        defer { unsafe { alloc.free(frame); } }
        if (_.send_buf.capacity() == 0) {
            _.send_buf.alloc = alloc;
        }
        _.send_buf.appendSlice(frame)?;
        _.finished_send = true;
    }

    pub fn reset(*_, code: DoqErrorCode) { _.reset_code = code; }
    pub fn stop(*_, code: DoqErrorCode) { _.stopped_code = code; }
    pub fn isReset(): bool { return _.reset_code != null; }
}

/// QUIC transport configuration (src/quic/quic_config.rs).
pub struct QuicTransportConfig {
    idle_timeout_ms: u64 = 30_000,
    max_concurrent_bidi_streams: u32 = 100,
    max_udp_payload_size: u16 = 1200,
    alpn: []const u8 = ALPN_DOQ,

    pub static fn defaultConfig(): QuicTransportConfig { return QuicTransportConfig{}; }
    pub fn withIdleTimeoutMs(*_, ms: u64): *QuicTransportConfig { _.idle_timeout_ms = ms; return _; }
    pub fn withMaxStreams(*_, max_s: u32): *QuicTransportConfig { _.max_concurrent_bidi_streams = max_s; return _; }
}

/// Builder for DNS-over-QUIC client streams (src/quic/quic_client_stream.rs).
pub struct QuicClientStreamBuilder {
    name_server: SocketAddr,
    dns_name: []u8 = [],
    bind_addr: SocketAddr? = null,
    transport: QuicTransportConfig = QuicTransportConfig.defaultConfig(),

    pub static fn init(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: []const u8): QuicClientStreamBuilder! {
        return QuicClientStreamBuilder{
            name_server: ns,
            dns_name: unsafe { alloc.dupe(u8, dns_name) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.dns_name.len > 0) unsafe { alloc.free(_.dns_name); }
    }

    pub fn withBindAddr(*_, addr: SocketAddr): *QuicClientStreamBuilder { _.bind_addr = addr; return _; }
    pub fn withTransport(*_, cfg: QuicTransportConfig): *QuicClientStreamBuilder { _.transport = cfg; return _; }
}

/// Server-side DoQ listener configuration & stream multiplexer (src/quic/quic_server.rs).
pub struct QuicDnsServer {
    local_addr: SocketAddr,
    transport: QuicTransportConfig = QuicTransportConfig.defaultConfig(),
    next_stream_id: u64 = 0,
    accepted_streams: u64 = 0,

    pub static fn init(local_addr: SocketAddr): QuicDnsServer {
        return QuicDnsServer{ local_addr: local_addr };
    }

    pub fn localAddr(): SocketAddr { return _.local_addr; }

    pub fn openIncomingStream(*_, peer: SocketAddr): QuicDnsStream {
        const sid = _.next_stream_id;
        _.next_stream_id += 4; // Client-initiated bidirectional QUIC stream IDs
        _.accepted_streams += 1;
        return QuicDnsStream.init(sid, peer);
    }
}
