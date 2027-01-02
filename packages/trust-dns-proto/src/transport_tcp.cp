// Source: crates.io/trust-dns-proto@0.23.2 (src/tcp/mod.rs, tcp_stream.rs, tcp_client_stream.rs)
// DNS-over-TCP transport (RFC 1035 §4.2.2, RFC 7766 pipelining & connection reuse, RFC 7828 keepalive):
// 2-byte big-endian length-prefixed framing, TcpFrameReader, TcpFrameWriter, TcpStreamState,
// TcpStream, TcpClientStream, and TcpConnectionPool.

import { bytesEq, readU16BE, writeU16BE } from "cap:bin";
import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { MAX_DNS_MESSAGE_SIZE, dupeBytes } from "./serialize_binary.cp";
import { DNS_HEADER_LEN } from "./op_header.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DNS_PORT_TCP,
    DnsAddr,
    Protocol,
    SerialMessage,
    DnsRequest,
    DnsResponse,
} from "./xfer_request.cp";
import {
    DnsMultiplexer,
    DnsMultiplexerSerialResponse,
} from "./xfer_multiplexer.cp";

const std = @import("std");

/// RFC 1035 §4.2.2 DNS-over-TCP 2-byte big-endian message length prefix.
pub const TCP_LENGTH_PREFIX_SIZE: usize = 2;
/// Maximum single DNS-over-TCP frame payload size (65535 bytes).
pub const TCP_MAX_FRAME_PAYLOAD: usize = MAX_DNS_MESSAGE_SIZE;
/// Default TCP idle keepalive timeout in milliseconds (10 seconds per RFC 7766).
pub const DEFAULT_TCP_IDLE_TIMEOUT_MS: u64 = 10000;
/// Default TCP connect timeout in milliseconds (5 seconds).
pub const DEFAULT_TCP_CONNECT_TIMEOUT_MS: u64 = 5000;
/// Default maximum queued outbound frames before backpressure.
pub const DEFAULT_TCP_WRITE_QUEUE_LIMIT: usize = 128;
/// Default maximum concurrent pooled connections per remote address.
pub const DEFAULT_TCP_POOL_SIZE: usize = 16;

// ============================================================================
// Pure Framing Helpers (RFC 1035 §4.2.2 — 2-Byte Big-Endian Length Prefix)
// ============================================================================

/// Encode a DNS wire message with its 2-byte big-endian TCP length prefix.
pub fn encodeTcpFrame(alloc: std.mem.Allocator, dns_payload: []const u8): ProtoErr![]u8 {
    if (dns_payload.len == 0 || dns_payload.len > TCP_MAX_FRAME_PAYLOAD) {
        return error.MaxBufferSizeExceeded;
    }
    let out = unsafe { alloc.alloc(u8, TCP_LENGTH_PREFIX_SIZE + dns_payload.len) } catch return error.OutOfMemory;
    * = writeU16BE(out[0..2], 0, dns_payload.len as u16);
    let i: usize = 0;
    while (i < dns_payload.len) {
        out[2 + i] = dns_payload[i];
        i += 1;
    }
    return out;
}

/// Decode a single complete 2-byte length-prefixed TCP frame from `buf`.
/// Returns the slice view of the DNS payload (excluding the 2-byte prefix) and total bytes consumed.
pub struct DecodedTcpFrame {
    payload: []const u8 = "";
    consumed: usize = 0;
}

pub fn decodeTcpFrame(buf: []const u8): ProtoErr!(DecodedTcpFrame?) {
    if (buf.len < TCP_LENGTH_PREFIX_SIZE) {
        return null;
    }
    const frame_len = (readU16BE(buf, 0) orelse return error.NotEnoughBytes) as usize;
    if (frame_len == 0) {
        return error.FormError;
    }
    if (buf.len < TCP_LENGTH_PREFIX_SIZE + frame_len) {
        return null;
    }
    return DecodedTcpFrame {
        payload: buf[TCP_LENGTH_PREFIX_SIZE..(TCP_LENGTH_PREFIX_SIZE + frame_len)],
        consumed: TCP_LENGTH_PREFIX_SIZE + frame_len,
    };
}

// ============================================================================
// TcpStreamState & TcpKeepaliveConfig
// ============================================================================

/// Lifecycle state of a `TcpStream` (mirrors `ReadTcpState` / `WriteTcpState`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TcpStreamState: u8 {
    Connecting = 0,
    Open = 1,
    ReadingLength = 2,
    ReadingBody = 3,
    Writing = 4,
    HalfClosed = 5,
    Closed = 6,
    Failed = 7,

    pub fn isUsable(): bool {
        return _ == TcpStreamState.Open
            || _ == TcpStreamState.ReadingLength
            || _ == TcpStreamState.ReadingBody
            || _ == TcpStreamState.Writing;
    }

    pub fn isTerminal(): bool {
        return _ == TcpStreamState.Closed || _ == TcpStreamState.Failed;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Connecting => "Connecting",
            .Open => "Open",
            .ReadingLength => "ReadingLength",
            .ReadingBody => "ReadingBody",
            .Writing => "Writing",
            .HalfClosed => "HalfClosed",
            .Closed => "Closed",
            .Failed => "Failed",
        };
    }
}

/// RFC 7766 & RFC 7828 TCP keepalive and pipelining configuration.
@[Copy, Clone, Debug]
pub struct TcpKeepaliveConfig {
    idle_timeout_ms: u64 = DEFAULT_TCP_IDLE_TIMEOUT_MS;
    connect_timeout_ms: u64 = DEFAULT_TCP_CONNECT_TIMEOUT_MS;
    max_pipelined_requests: usize = 64;
    enable_edns_keepalive: bool = true;
    nodelay: bool = true;

    pub static fn defaultConfig(): TcpKeepaliveConfig {
        return TcpKeepaliveConfig {};
    }

    /// Convert `idle_timeout_ms` to RFC 7828 100-millisecond units.
    pub fn toEdnsKeepaliveUnits(): u16 {
        const units = _.idle_timeout_ms / 100;
        return if (units > 65535) 65535 else (units as u16);
    }

    /// Apply a server-advertised RFC 7828 keepalive timeout (in 100ms units).
    pub fn applyServerKeepalive(*_, timeout_100ms: u16) {
        _.idle_timeout_ms = (timeout_100ms as u64) * 100;
    }
}

// ============================================================================
// TcpFrameReader (Incremental Partial-Read Streaming Framer)
// ============================================================================

/// Incremental byte-stream reader that reassembles arbitrary partial TCP chunks
/// into complete 2-byte length-prefixed DNS `SerialMessage`s (supports pipelining).
pub struct TcpFrameReader {
    peer_addr: DnsAddr = DnsAddr.localhostV4(DNS_PORT_TCP);
    len_buf: [2]u8 = [0; 2];
    len_filled: usize = 0;
    expected_body_len: usize = 0;
    body_buf: ManagedVec<u8>? = null;
    frames_decoded: u64 = 0;
    bytes_ingested: u64 = 0;

    pub static fn init(peer_addr: DnsAddr): TcpFrameReader {
        return TcpFrameReader {
            peer_addr: peer_addr,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.body_buf != null) {
            _.body_buf.?.deinit();
            _.body_buf = null;
        }
    }

    pub fn isMidFrame(): bool {
        return _.len_filled > 0 || _.expected_body_len > 0;
    }

    pub fn getFramesDecoded(): u64 { return _.frames_decoded; }
    pub fn getBytesIngested(): u64 { return _.bytes_ingested; }

    /// Reset internal partial-read buffers.
    pub fn reset(*_) {
        _.len_filled = 0;
        _.expected_body_len = 0;
        if (_.body_buf != null) {
            _.body_buf.?.clearRetainingCapacity();
        }
    }

    /// Feed an arbitrary slice of incoming TCP bytes and append any completed `SerialMessage`s
    /// into `out_messages`. Returns the number of complete frames decoded from this chunk.
    pub fn feedBytes(
        *_,
        alloc: std.mem.Allocator,
        chunk: []const u8,
        out_messages: *ManagedVec<SerialMessage>,
    ): ProtoErr!usize {
        let pos: usize = 0;
        let completed: usize = 0;
        _.bytes_ingested += chunk.len as u64;

        while (pos < chunk.len) {
            if (_.expected_body_len == 0) {
                // Accumulate 2-byte big-endian length prefix
                const need = TCP_LENGTH_PREFIX_SIZE - _.len_filled;
                const avail = chunk.len - pos;
                const take = if (avail < need) avail else need;
                let i: usize = 0;
                while (i < take) {
                    _.len_buf[_.len_filled + i] = chunk[pos + i];
                    i += 1;
                }
                _.len_filled += take;
                pos += take;

                if (_.len_filled == TCP_LENGTH_PREFIX_SIZE) {
                    const frame_len = (readU16BE(_.len_buf[0..2], 0) orelse return error.DecodeError) as usize;
                    if (frame_len == 0) {
                        _.reset();
                        return error.FormError;
                    }
                    _.expected_body_len = frame_len;
                    _.len_filled = 0;
                    if (_.body_buf == null) {
                        _.body_buf = ManagedVec<u8>.init(alloc);
                    }
                    _.body_buf.?.clearRetainingCapacity();
                    _.body_buf.?.reserve(frame_len) catch return error.OutOfMemory;
                }
            } else {
                // Accumulate frame body bytes
                if (_.body_buf == null) {
                    _.body_buf = ManagedVec<u8>.init(alloc);
                }
                const need = _.expected_body_len - _.body_buf.?.items.len;
                const avail = chunk.len - pos;
                const take = if (avail < need) avail else need;
                _.body_buf.?.appendSlice(chunk[pos..(pos + take)]) catch return error.OutOfMemory;
                pos += take;

                if (_.body_buf.?.items.len == _.expected_body_len) {
                    const msg = SerialMessage.init(alloc, _.body_buf.?.items, _.peer_addr)?;
                    out_messages.push(msg) catch {
                        let tmp = msg;
                        tmp.deinit(alloc);
                        return error.OutOfMemory;
                    };
                    _.frames_decoded += 1;
                    completed += 1;
                    _.expected_body_len = 0;
                    _.body_buf.?.clearRetainingCapacity();
                }
            }
        }
        return completed;
    }
}

// ============================================================================
// TcpFrameWriter (Incremental Partial-Write Streaming Framer)
// ============================================================================

/// Incremental byte-stream writer that frames outgoing `SerialMessage`s with 2-byte
/// big-endian length prefixes and tracks partial socket writes.
pub struct TcpFrameWriter {
    buffer: ManagedVec<u8>? = null;
    write_offset: usize = 0;
    max_buffered_bytes: usize = 512 * 1024;
    frames_queued: u64 = 0;
    bytes_flushed: u64 = 0;

    pub static fn init(): TcpFrameWriter {
        return TcpFrameWriter {};
    }

    pub static fn withLimit(max_buffered_bytes: usize): TcpFrameWriter {
        return TcpFrameWriter {
            max_buffered_bytes: if (max_buffered_bytes < 4096) 4096 else max_buffered_bytes,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.buffer != null) {
            _.buffer.?.deinit();
            _.buffer = null;
        }
    }

    pub fn pendingBytes(): usize {
        if (_.buffer == null || _.write_offset >= _.buffer.?.items.len) {
            return 0;
        }
        return _.buffer.?.items.len - _.write_offset;
    }

    pub fn isEmpty(): bool { return _.pendingBytes() == 0; }
    pub fn getFramesQueued(): u64 { return _.frames_queued; }
    pub fn getBytesFlushed(): u64 { return _.bytes_flushed; }

    /// Queue a DNS payload with its 2-byte length prefix.
    pub fn enqueuePayload(*_, alloc: std.mem.Allocator, payload: []const u8): ProtoErr!void {
        if (payload.len == 0 || payload.len > TCP_MAX_FRAME_PAYLOAD) {
            return error.MaxBufferSizeExceeded;
        }
        if (_.pendingBytes() + TCP_LENGTH_PREFIX_SIZE + payload.len > _.max_buffered_bytes) {
            return error.Busy;
        }
        let len_hdr: [2]u8 = [0; 2];
        * = writeU16BE(len_hdr[0..2], 0, payload.len as u16);
        if (_.buffer == null) {
            _.buffer = ManagedVec<u8>.init(alloc);
        }
        _.buffer.?.appendSlice(len_hdr[0..2]) catch return error.OutOfMemory;
        _.buffer.?.appendSlice(payload) catch return error.OutOfMemory;
        _.frames_queued += 1;
    }

    /// Return the contiguous unread slice of bytes ready to be written to the TCP socket.
    pub fn pendingSlice(): []const u8 {
        if (_.buffer == null || _.write_offset >= _.buffer.?.items.len) {
            return "";
        }
        return _.buffer.?.items[_.write_offset.._.buffer.?.items.len];
    }

    /// Advance the write cursor after `n` bytes were accepted by the underlying socket.
    pub fn consumeWritten(*_, n: usize) {
        const avail = _.pendingBytes();
        const step = if (n > avail) avail else n;
        _.write_offset += step;
        _.bytes_flushed += step as u64;
        if (_.buffer == null) {
            _.write_offset = 0;
            return;
        }
        if (_.write_offset >= _.buffer.?.items.len) {
            _.buffer.?.clearRetainingCapacity();
            _.write_offset = 0;
        } else if (_.write_offset >= 4096) {
            // Compact buffer to prevent unbounded growth
            const rem = _.buffer.?.items.len - _.write_offset;
            let i: usize = 0;
            while (i < rem) {
                _.buffer.?.items[i] = _.buffer.?.items[_.write_offset + i];
                i += 1;
            }
            _.buffer.?.truncate(rem);
            _.write_offset = 0;
        }
    }

    /// Copy up to `dst.len` pending bytes into `dst` and advance the write cursor.
    pub fn drainInto(*_, dst: []u8): usize {
        const src = _.pendingSlice();
        const n = if (src.len < dst.len) src.len else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = src[i];
            i += 1;
        }
        _.consumeWritten(n);
        return n;
    }
}

// ============================================================================
// TcpStreamStats & TcpStream
// ============================================================================

/// Telemetry counters for a `TcpStream`.
@[Copy, Clone, Debug]
pub struct TcpStreamStats {
    frames_sent: u64 = 0;
    frames_received: u64 = 0;
    bytes_sent: u64 = 0;
    bytes_received: u64 = 0;
    partial_reads: u64 = 0;
    partial_writes: u64 = 0;
    keepalive_resets: u64 = 0;

    pub static fn zero(): TcpStreamStats {
        return TcpStreamStats {};
    }
}

/// Full-duplex framed DNS-over-TCP stream (mirrors `tcp::TcpStream`).
pub struct TcpStream {
    peer_addr: DnsAddr;
    state: TcpStreamState = TcpStreamState.Open;
    keepalive: TcpKeepaliveConfig = TcpKeepaliveConfig.defaultConfig();
    reader: TcpFrameReader;
    writer: TcpFrameWriter = TcpFrameWriter.init();
    inbound_queue: ManagedVec<SerialMessage>? = null;
    last_activity_ms: u64 = 0;
    stats: TcpStreamStats = TcpStreamStats.zero();

    pub static fn init(peer_addr: DnsAddr, now_ms: u64): TcpStream {
        return TcpStream {
            peer_addr: peer_addr,
            state: TcpStreamState.Open,
            reader: TcpFrameReader.init(peer_addr),
            last_activity_ms: now_ms,
        };
    }

    pub static fn withConfig(
        peer_addr: DnsAddr,
        keepalive: TcpKeepaliveConfig,
        now_ms: u64,
    ): TcpStream {
        return TcpStream {
            peer_addr: peer_addr,
            state: TcpStreamState.Open,
            keepalive: keepalive,
            reader: TcpFrameReader.init(peer_addr),
            last_activity_ms: now_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.reader.deinit(alloc);
        _.writer.deinit(alloc);
        if (_.inbound_queue != null) {
            let i: usize = 0;
            while (i < _.inbound_queue.?.items.len) {
                _.inbound_queue.?.items[i].deinit(alloc);
                i += 1;
            }
            _.inbound_queue.?.deinit();
            _.inbound_queue = null;
        }
        _.state = TcpStreamState.Closed;
    }

    pub fn getPeerAddr(): DnsAddr { return _.peer_addr; }
    pub fn getState(): TcpStreamState { return _.state; }
    pub fn getStats(): TcpStreamStats { return _.stats; }
    pub fn isUsable(): bool { return _.state.isUsable(); }
    pub fn pendingWriteBytes(): usize { return _.writer.pendingBytes(); }
    pub fn inboundCount(): usize {
        if (_.inbound_queue == null) { return 0; }
        return _.inbound_queue.?.items.len;
    }

    /// Check if this TCP stream has exceeded its RFC 7766 idle keepalive timeout.
    pub fn isIdleExpired(now_ms: u64): bool {
        if (_.keepalive.idle_timeout_ms == 0) {
            return false;
        }
        return now_ms >= _.last_activity_ms + _.keepalive.idle_timeout_ms;
    }

    /// Queue a `SerialMessage` for 2-byte length-prefixed transmission.
    pub fn sendSerial(*_, alloc: std.mem.Allocator, msg: *const SerialMessage, now_ms: u64): ProtoErr!void {
        if (!_.state.isUsable()) {
            return error.Canceled;
        }
        _.writer.enqueuePayload(alloc, msg.bytes())?;
        _.last_activity_ms = now_ms;
        _.stats.frames_sent += 1;
        _.stats.bytes_sent += (TCP_LENGTH_PREFIX_SIZE + msg.len()) as u64;
        _.state = TcpStreamState.Writing;
    }

    /// Drain up to `dst.len` framed wire bytes for writing to the underlying TCP socket.
    pub fn pollWriteBytes(*_, dst: []u8, now_ms: u64): usize {
        const n = _.writer.drainInto(dst);
        if (n > 0) {
            _.last_activity_ms = now_ms;
            if (!_.writer.isEmpty()) {
                _.stats.partial_writes += 1;
            } else if (_.state == TcpStreamState.Writing) {
                _.state = TcpStreamState.Open;
            }
        }
        return n;
    }

    /// Feed raw bytes read from the TCP socket into the incremental framer.
    /// Returns the number of complete DNS messages decoded.
    pub fn feedReadBytes(*_, alloc: std.mem.Allocator, chunk: []const u8, now_ms: u64): ProtoErr!usize {
        if (chunk.len == 0) {
            _.state = TcpStreamState.HalfClosed;
            return 0;
        }
        if (_.inbound_queue == null) {
            _.inbound_queue = ManagedVec<SerialMessage>.init(alloc);
        }
        const count = _.reader.feedBytes(alloc, chunk, &_.inbound_queue.?) catch |e| {
            _.state = TcpStreamState.Failed;
            return e;
        };
        _.last_activity_ms = now_ms;
        _.stats.bytes_received += chunk.len as u64;
        _.stats.frames_received += count as u64;
        if (_.reader.isMidFrame()) {
            _.stats.partial_reads += 1;
            _.state = if (_.reader.expected_body_len == 0) TcpStreamState.ReadingLength else TcpStreamState.ReadingBody;
        } else {
            _.state = TcpStreamState.Open;
        }
        return count;
    }

    /// Pop the next decoded inbound `SerialMessage`.
    pub fn popInbound(*_): SerialMessage? {
        if (_.inbound_queue == null || _.inbound_queue.?.items.len == 0) {
            return null;
        }
        return _.inbound_queue.?.orderedRemove(0);
    }

    pub fn close(*_) {
        _.state = TcpStreamState.Closed;
    }
}

// ============================================================================
// TcpClientStream (Pipelined Client Stream with Multiplexing)
// ============================================================================

/// High-level DNS-over-TCP client stream combining `TcpStream` framing with
/// `DnsMultiplexer` RFC 7766 pipelining (mirrors `tcp::TcpClientStream`).
pub struct TcpClientStream {
    stream: TcpStream;
    mux: DnsMultiplexer;

    pub static fn init(peer_addr: DnsAddr, now_ms: u64): TcpClientStream {
        return TcpClientStream {
            stream: TcpStream.init(peer_addr, now_ms),
            mux: DnsMultiplexer.init(peer_addr, Protocol.Tcp),
        };
    }

    pub static fn withConfig(
        peer_addr: DnsAddr,
        keepalive: TcpKeepaliveConfig,
        timeout_ms: u64,
        seed: u64,
        now_ms: u64,
    ): TcpClientStream {
        return TcpClientStream {
            stream: TcpStream.withConfig(peer_addr, keepalive, now_ms),
            mux: DnsMultiplexer.withConfig(peer_addr, Protocol.Tcp, timeout_ms, keepalive.max_pipelined_requests, seed),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.mux.deinit(alloc);
        _.stream.deinit(alloc);
    }

    pub fn getPeerAddr(): DnsAddr { return _.stream.getPeerAddr(); }
    pub fn getState(): TcpStreamState { return _.stream.getState(); }
    pub fn inFlightCount(): usize { return _.mux.inFlightCount(); }
    pub fn isIdleExpired(now_ms: u64): bool { return _.stream.isIdleExpired(now_ms); }

    /// Enqueue a `DnsRequest` for pipelined TCP transmission, framing it immediately into the write buffer.
    pub fn sendRequest(*_, alloc: std.mem.Allocator, request: *DnsRequest, now_ms: u64): ProtoErr!u16 {
        const wire_id = _.mux.sendRequest(alloc, request, now_ms)?;
        while (out_msg := _.mux.popOutgoing()) {
            let owned = SerialMessage { message: out_msg.message, owned: out_msg.owned, addr: out_msg.addr };
            defer owned.deinit(alloc);
            _.stream.sendSerial(alloc, &owned, now_ms)?;
        }
        return wire_id;
    }

    /// Drain framed bytes ready to write to the TCP socket.
    pub fn pollWriteBytes(*_, dst: []u8, now_ms: u64): usize {
        return _.stream.pollWriteBytes(dst, now_ms);
    }

    /// Feed raw bytes received from the TCP socket and demux all completed responses.
    pub fn receiveBytes(
        *_,
        alloc: std.mem.Allocator,
        chunk: []const u8,
        now_ms: u64,
        out_responses: *ManagedVec<DnsMultiplexerSerialResponse>,
    ): ProtoErr!usize {
        * = _.stream.feedReadBytes(alloc, chunk, now_ms)?;
        let matched: usize = 0;
        while (in_msg := _.stream.popInbound()) {
            let owned = SerialMessage { message: in_msg.message, owned: in_msg.owned, addr: in_msg.addr };
            defer owned.deinit(alloc);
            if (demuxed := _.mux.receiveSerialMessage(alloc, &owned)?) {
                out_responses.push(demuxed) catch {
                    let tmp = demuxed;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                matched += 1;
            }
        }
        return matched;
    }

    /// Sweep expired in-flight requests and close idle connections if keepalive elapsed.
    pub fn tick(*_, alloc: std.mem.Allocator, now_ms: u64): usize {
        const expired = _.mux.expireTimeouts(alloc, now_ms);
        if (_.mux.inFlightCount() == 0 && _.stream.isIdleExpired(now_ms)) {
            _.stream.close();
        }
        return expired;
    }

    pub fn shutdown(*_, alloc: std.mem.Allocator) {
        _.mux.shutdown(alloc);
        _.stream.close();
    }
}

// ============================================================================
// TcpConnectionPool (RFC 7766 Persistent Connection Reuse Pool)
// ============================================================================

/// Pooled DNS-over-TCP connection manager supporting idle keepalive eviction and connection reuse.
pub struct TcpConnectionPool {
    max_connections: usize = DEFAULT_TCP_POOL_SIZE;
    keepalive: TcpKeepaliveConfig = TcpKeepaliveConfig.defaultConfig();
    connections: ManagedVec<TcpClientStream>? = null;

    pub static fn init(max_connections: usize, keepalive: TcpKeepaliveConfig): TcpConnectionPool {
        return TcpConnectionPool {
            max_connections: if (max_connections == 0) DEFAULT_TCP_POOL_SIZE else max_connections,
            keepalive: keepalive,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.connections != null) {
            let i: usize = 0;
            while (i < _.connections.?.items.len) {
                _.connections.?.items[i].deinit(alloc);
                i += 1;
            }
            _.connections.?.deinit();
            _.connections = null;
        }
    }

    pub fn len(): usize {
        if (_.connections == null) { return 0; }
        return _.connections.?.items.len;
    }

    /// Find an active usable connection to `peer_addr`, or create a new one if below capacity.
    pub fn acquire(*_, alloc: std.mem.Allocator, peer_addr: DnsAddr, now_ms: u64): ProtoErr!*TcpClientStream {
        if (_.connections == null) {
            _.connections = ManagedVec<TcpClientStream>.init(alloc);
        }
        let i: usize = 0;
        while (i < _.connections.?.items.len) {
            if (_.connections.?.items[i].getPeerAddr().equals(peer_addr)
                && _.connections.?.items[i].getState().isUsable()
                && !_.connections.?.items[i].isIdleExpired(now_ms))
            {
                return &_.connections.?.items[i];
            }
            i += 1;
        }
        if (_.connections.?.items.len >= _.max_connections) {
            // Try evicting idle connections first
            * = _.evictIdle(alloc, now_ms);
            if (_.connections.?.items.len >= _.max_connections) {
                return error.Busy;
            }
        }
        const seed: u64 = 0x517CC1B727220A95 ^ (now_ms + (_.connections.?.items.len as u64));
        const conn = TcpClientStream.withConfig(peer_addr, _.keepalive, 5000, seed, now_ms);
        _.connections.?.push(conn) catch return error.OutOfMemory;
        return &_.connections.?.items[_.connections.?.items.len - 1];
    }

    /// Evict all closed or idle-expired connections from the pool. Returns count evicted.
    pub fn evictIdle(*_, alloc: std.mem.Allocator, now_ms: u64): usize {
        if (_.connections == null) { return 0; }
        let evicted: usize = 0;
        let i: usize = 0;
        while (i < _.connections.?.items.len) {
            const stale = !_.connections.?.items[i].getState().isUsable()
                || (_.connections.?.items[i].inFlightCount() == 0 && _.connections.?.items[i].isIdleExpired(now_ms));
            if (stale) {
                _.connections.?.items[i].deinit(alloc);
                * = _.connections.?.orderedRemove(i);
                evicted += 1;
            } else {
                i += 1;
            }
        }
        return evicted;
    }
}
