// Source: crates.io/trust-dns-proto@0.23.2 (src/https/*, RFC 9113 HTTP/2 framing, RFC 8484 DoH over HTTP/2)
// HTTP/2 DoH framing & connection state machine: H2DoHFrameType, H2DoHFrameHeader, H2DoHSettings,
// H2StreamState, H2DoHStream, H2DoHConnection, flow-control windows, GOAWAY draining, and PING keepalive.

import { bytesEq, readU16BE, readU32BE, writeU16BE, writeU32BE } from "cap:bin";
import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { dupeBytes } from "./serialize_binary.cp";
import { DnsAddr, Protocol, DnsResponse } from "./xfer_request.cp";
import {
    MIME_APPLICATION_DNS,
    DEFAULT_DOH_PATH,
    HTTP_STATUS_OK,
    HttpsMethod,
    HttpsRequest,
    HttpsResponse,
} from "./transport_https.cp";

const std = @import("std");

/// RFC 9113 §3.4 HTTP/2 Client Connection Preface (24 bytes).
pub const H2_CLIENT_PREFACE: []const u8 = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
/// Fixed HTTP/2 frame header size in bytes (9 bytes).
pub const H2_FRAME_HEADER_LEN: usize = 9;
/// Default HTTP/2 initial flow-control window size (65,535 bytes, RFC 9113 §6.9.2).
pub const H2_DEFAULT_WINDOW_SIZE: i64 = 65535;
/// Maximum HTTP/2 flow-control window size (2^31 - 1).
pub const H2_MAX_WINDOW_SIZE: i64 = 2147483647;
/// Default HTTP/2 maximum frame payload size (16,384 bytes, RFC 9113 §4.2).
pub const H2_DEFAULT_MAX_FRAME_SIZE: u32 = 16384;
/// Upper bound for HTTP/2 MAX_FRAME_SIZE setting (16,777,215 bytes).
pub const H2_MAX_ALLOWED_FRAME_SIZE: u32 = 16777215;

/// HTTP/2 Frame Flags (RFC 9113 §6).
pub const H2_FLAG_ACK: u8 = 0x01;
pub const H2_FLAG_END_STREAM: u8 = 0x01;
pub const H2_FLAG_END_HEADERS: u8 = 0x04;
pub const H2_FLAG_PADDED: u8 = 0x08;
pub const H2_FLAG_PRIORITY: u8 = 0x20;

// ============================================================================
// H2DoHFrameType, H2DoHErrorCode & H2DoHFrameHeader
// ============================================================================

/// HTTP/2 frame types relevant to DoH transport (RFC 9113 §6).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum H2DoHFrameType: u8 {
    Data = 0x0,
    Headers = 0x1,
    Priority = 0x2,
    RstStream = 0x3,
    Settings = 0x4,
    PushPromise = 0x5,
    Ping = 0x6,
    GoAway = 0x7,
    WindowUpdate = 0x8,
    Continuation = 0x9,

    pub static fn fromU8(v: u8): H2DoHFrameType? {
        return switch (v) {
            0x0 => H2DoHFrameType.Data,
            0x1 => H2DoHFrameType.Headers,
            0x2 => H2DoHFrameType.Priority,
            0x3 => H2DoHFrameType.RstStream,
            0x4 => H2DoHFrameType.Settings,
            0x5 => H2DoHFrameType.PushPromise,
            0x6 => H2DoHFrameType.Ping,
            0x7 => H2DoHFrameType.GoAway,
            0x8 => H2DoHFrameType.WindowUpdate,
            0x9 => H2DoHFrameType.Continuation,
            else => null,
        };
    }

    pub fn toU8(): u8 { return @intFromEnum(_); }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Data => "DATA",
            .Headers => "HEADERS",
            .Priority => "PRIORITY",
            .RstStream => "RST_STREAM",
            .Settings => "SETTINGS",
            .PushPromise => "PUSH_PROMISE",
            .Ping => "PING",
            .GoAway => "GOAWAY",
            .WindowUpdate => "WINDOW_UPDATE",
            .Continuation => "CONTINUATION",
        };
    }
}

/// HTTP/2 error codes (RFC 9113 §7).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum H2DoHErrorCode: u32 {
    NoError = 0x0,
    ProtocolError = 0x1,
    InternalError = 0x2,
    FlowControlError = 0x3,
    SettingsTimeout = 0x4,
    StreamClosed = 0x5,
    FrameSizeError = 0x6,
    RefusedStream = 0x7,
    Cancel = 0x8,
    CompressionError = 0x9,
    ConnectError = 0xA,
    EnhanceYourCalm = 0xB,
    InadequateSecurity = 0xC,
    Http11Required = 0xD,

    pub static fn fromU32(code: u32): H2DoHErrorCode {
        return switch (code) {
            0x0 => H2DoHErrorCode.NoError,
            0x1 => H2DoHErrorCode.ProtocolError,
            0x2 => H2DoHErrorCode.InternalError,
            0x3 => H2DoHErrorCode.FlowControlError,
            0x4 => H2DoHErrorCode.SettingsTimeout,
            0x5 => H2DoHErrorCode.StreamClosed,
            0x6 => H2DoHErrorCode.FrameSizeError,
            0x7 => H2DoHErrorCode.RefusedStream,
            0x8 => H2DoHErrorCode.Cancel,
            0x9 => H2DoHErrorCode.CompressionError,
            0xA => H2DoHErrorCode.ConnectError,
            0xB => H2DoHErrorCode.EnhanceYourCalm,
            0xC => H2DoHErrorCode.InadequateSecurity,
            0xD => H2DoHErrorCode.Http11Required,
            else => H2DoHErrorCode.InternalError,
        };
    }

    pub fn toU32(): u32 { return @intFromEnum(_); }
}

/// 9-byte HTTP/2 Frame Header (24-bit Length + 8-bit Type + 8-bit Flags + 31-bit Stream ID).
@[Copy, Clone, Debug]
pub struct H2DoHFrameHeader {
    length: u32 = 0;
    frame_type: H2DoHFrameType = H2DoHFrameType.Data;
    flags: u8 = 0;
    stream_id: u32 = 0;

    pub static fn init(length: u32, frame_type: H2DoHFrameType, flags: u8, stream_id: u32): ProtoErr!H2DoHFrameHeader {
        if (length > H2_MAX_ALLOWED_FRAME_SIZE) {
            return error.MaxBufferSizeExceeded;
        }
        return H2DoHFrameHeader {
            length: length,
            frame_type: frame_type,
            flags: flags,
            stream_id: stream_id & 0x7FFFFFFF,
        };
    }

    /// Encode this 9-byte frame header into a fixed array.
    pub fn toBytes(): [9]u8 {
        let out: [9]u8 = [0; 9];
        out[0] = ((_.length >> 16) & 0xFF) as u8;
        out[1] = ((_.length >> 8) & 0xFF) as u8;
        out[2] = (_.length & 0xFF) as u8;
        out[3] = _.frame_type.toU8();
        out[4] = _.flags;
        * = writeU32BE(out[5..9], 0, _.stream_id & 0x7FFFFFFF);
        return out;
    }

    /// Decode a 9-byte HTTP/2 frame header from `buf`.
    pub static fn fromBytes(buf: []const u8): ProtoErr!H2DoHFrameHeader {
        if (buf.len < H2_FRAME_HEADER_LEN) {
            return error.NotEnoughBytes;
        }
        const length: u32 = ((buf[0] as u32) << 16) | ((buf[1] as u32) << 8) | (buf[2] as u32);
        const ft = H2DoHFrameType.fromU8(buf[3]) orelse return error.DecodeError;
        const flags = buf[4];
        const sid_raw = readU32BE(buf, 5) orelse return error.NotEnoughBytes;
        return H2DoHFrameHeader {
            length: length,
            frame_type: ft,
            flags: flags,
            stream_id: sid_raw & 0x7FFFFFFF,
        };
    }

    pub fn hasEndStream(): bool { return (_.flags & H2_FLAG_END_STREAM) != 0; }
    pub fn hasEndHeaders(): bool { return (_.flags & H2_FLAG_END_HEADERS) != 0; }
    pub fn isAck(): bool { return (_.flags & H2_FLAG_ACK) != 0; }
}

// ============================================================================
// H2DoHSettings (RFC 9113 §6.5 SETTINGS Frame)
// ============================================================================

/// HTTP/2 SETTINGS parameters tailored for DNS-over-HTTPS connections.
@[Copy, Clone, Debug]
pub struct H2DoHSettings {
    header_table_size: u32 = 4096;
    enable_push: bool = false;
    max_concurrent_streams: u32 = 128;
    initial_window_size: u32 = 65535;
    max_frame_size: u32 = H2_DEFAULT_MAX_FRAME_SIZE;
    max_header_list_size: u32 = 16384;

    pub static fn defaultDoh(): H2DoHSettings {
        return H2DoHSettings {};
    }

    /// Encode this settings struct into a complete HTTP/2 SETTINGS frame (header + 6-byte pairs).
    pub fn encodeSettingsFrame(alloc: std.mem.Allocator): ProtoErr![]u8 {
        const pair_count: usize = 5;
        const payload_len: u32 = (pair_count * 6) as u32;
        let out = unsafe { alloc.alloc(u8, H2_FRAME_HEADER_LEN + (payload_len as usize)) } catch return error.OutOfMemory;
        const hdr = H2DoHFrameHeader.init(payload_len, H2DoHFrameType.Settings, 0, 0)?;
        const hb = hdr.toBytes();
        let i: usize = 0;
        while (i < 9) {
            out[i] = hb[i];
            i += 1;
        }
        // Pair 1: ENABLE_PUSH (0x2)
        * = writeU16BE(out[9..11], 0, 0x0002);
        * = writeU32BE(out[11..15], 0, if (_.enable_push) 1 else 0);
        // Pair 2: MAX_CONCURRENT_STREAMS (0x3)
        * = writeU16BE(out[15..17], 0, 0x0003);
        * = writeU32BE(out[17..21], 0, _.max_concurrent_streams);
        // Pair 3: INITIAL_WINDOW_SIZE (0x4)
        * = writeU16BE(out[21..23], 0, 0x0004);
        * = writeU32BE(out[23..27], 0, _.initial_window_size);
        // Pair 4: MAX_FRAME_SIZE (0x5)
        * = writeU16BE(out[27..29], 0, 0x0005);
        * = writeU32BE(out[29..33], 0, _.max_frame_size);
        // Pair 5: MAX_HEADER_LIST_SIZE (0x6)
        * = writeU16BE(out[33..35], 0, 0x0006);
        * = writeU32BE(out[35..39], 0, _.max_header_list_size);
        return out;
    }

    /// Apply a raw SETTINGS frame payload (multiple of 6 bytes) onto this settings struct.
    pub fn applyPayload(*_, payload: []const u8): ProtoErr!void {
        if ((payload.len % 6) != 0) {
            return error.FormError;
        }
        let pos: usize = 0;
        while (pos < payload.len) {
            const id = readU16BE(payload, pos) orelse return error.DecodeError;
            const val = readU32BE(payload, pos + 2) orelse return error.DecodeError;
            switch (id) {
                0x0001 => _.header_table_size = val,
                0x0002 => {
                    if (val > 1) { return error.FormError; }
                    _.enable_push = val == 1;
                },
                0x0003 => _.max_concurrent_streams = val,
                0x0004 => {
                    if (val > 0x7FFFFFFF) { return error.Overflow; }
                    _.initial_window_size = val;
                },
                0x0005 => {
                    if (val < H2_DEFAULT_MAX_FRAME_SIZE || val > H2_MAX_ALLOWED_FRAME_SIZE) {
                        return error.FormError;
                    }
                    _.max_frame_size = val;
                },
                0x0006 => _.max_header_list_size = val,
                else => {},
            }
            pos += 6;
        }
    }
}

// ============================================================================
// H2StreamState & H2DoHStream
// ============================================================================

/// RFC 9113 §5.1 HTTP/2 Stream State Machine.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum H2StreamState: u8 {
    Idle = 0,
    Open = 1,
    HalfClosedLocal = 2,
    HalfClosedRemote = 3,
    Closed = 4,

    pub fn canSend(): bool {
        return _ == H2StreamState.Open || _ == H2StreamState.HalfClosedRemote;
    }

    pub fn canRecv(): bool {
        return _ == H2StreamState.Open || _ == H2StreamState.HalfClosedLocal;
    }

    pub fn isClosed(): bool { return _ == H2StreamState.Closed; }
}

/// Single HTTP/2 DoH stream tracking flow-control windows, status code, and assembled DATA body.
pub struct H2DoHStream {
    stream_id: u32 = 1;
    state: H2StreamState = H2StreamState.Open;
    send_window: i64 = H2_DEFAULT_WINDOW_SIZE;
    recv_window: i64 = H2_DEFAULT_WINDOW_SIZE;
    response_status: u16 = HTTP_STATUS_OK;
    original_dns_id: u16 = 0;
    recv_body: ManagedVec<u8>? = null;
    reset_error: H2DoHErrorCode = H2DoHErrorCode.NoError;

    pub static fn init(stream_id: u32, original_dns_id: u16, initial_window: u32): H2DoHStream {
        return H2DoHStream {
            stream_id: stream_id,
            state: H2StreamState.Open,
            send_window: initial_window as i64,
            recv_window: initial_window as i64,
            original_dns_id: original_dns_id,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.recv_body != null) {
            _.recv_body.?.deinit();
            _.recv_body = null;
        }
        _.state = H2StreamState.Closed;
    }

    pub fn getStreamId(): u32 { return _.stream_id; }
    pub fn getState(): H2StreamState { return _.state; }
    pub fn getSendWindow(): i64 { return _.send_window; }
    pub fn getRecvWindow(): i64 { return _.recv_window; }
    pub fn getResponseStatus(): u16 { return _.response_status; }
    pub fn getOriginalDnsId(): u16 { return _.original_dns_id; }
    pub fn recvBodySlice(): []const u8 {
        if (_.recv_body == null) { return &.{}; }
        return _.recv_body.?.items;
    }

    pub fn markEndStreamLocal(*_) {
        _.state = if (_.state == H2StreamState.HalfClosedRemote)
            H2StreamState.Closed
        else
            H2StreamState.HalfClosedLocal;
    }

    pub fn markEndStreamRemote(*_) {
        _.state = if (_.state == H2StreamState.HalfClosedLocal)
            H2StreamState.Closed
        else
            H2StreamState.HalfClosedRemote;
    }

    pub fn consumeSendWindow(*_, bytes: usize): ProtoErr!void {
        if ((bytes as i64) > _.send_window) {
            return error.Busy;
        }
        _.send_window -= bytes as i64;
    }

    pub fn updateSendWindow(*_, increment: u32): ProtoErr!void {
        if (increment == 0) {
            return error.FormError;
        }
        const next = _.send_window + (increment as i64);
        if (next > H2_MAX_WINDOW_SIZE) {
            return error.Overflow;
        }
        _.send_window = next;
    }

    pub fn feedData(*_, alloc: std.mem.Allocator, data: []const u8, end_stream: bool): ProtoErr!void {
        if (!_.state.canRecv()) {
            return error.Canceled;
        }
        if ((data.len as i64) > _.recv_window) {
            return error.MaxBufferSizeExceeded;
        }
        _.recv_window -= data.len as i64;
        if (data.len > 0) {
            if (_.recv_body == null) {
                _.recv_body = ManagedVec<u8>.init(alloc);
            }
            _.recv_body.?.appendSlice(data) catch return error.OutOfMemory;
        }
        if (end_stream) {
            _.markEndStreamRemote();
        }
    }

    pub fn reset(*_, code: H2DoHErrorCode) {
        _.reset_error = code;
        _.state = H2StreamState.Closed;
    }
}

// ============================================================================
// H2DoHConnection (Multiplexed HTTP/2 DoH Connection Manager)
// ============================================================================

/// Telemetry counters for `H2DoHConnection`.
@[Copy, Clone, Debug]
pub struct H2DoHStats {
    streams_opened: u64 = 0;
    streams_completed: u64 = 0;
    streams_reset: u64 = 0;
    data_frames_sent: u64 = 0;
    data_frames_received: u64 = 0;
    pings_sent: u64 = 0;
    pings_acked: u64 = 0;
    goaway_received: bool = false;

    pub static fn zero(): H2DoHStats {
        return H2DoHStats {};
    }
}

/// Multiplexed HTTP/2 connection state machine for DNS-over-HTTPS (RFC 9113 + RFC 8484).
pub struct H2DoHConnection {
    peer_addr: DnsAddr;
    local_settings: H2DoHSettings = H2DoHSettings.defaultDoh();
    remote_settings: H2DoHSettings = H2DoHSettings.defaultDoh();
    conn_send_window: i64 = H2_DEFAULT_WINDOW_SIZE;
    conn_recv_window: i64 = H2_DEFAULT_WINDOW_SIZE;
    next_stream_id: u32 = 1;
    last_goaway_stream_id: u32 = 0x7FFFFFFF;
    draining: bool = false;
    preface_sent: bool = false;
    streams: ManagedVec<H2DoHStream>? = null;
    out_frames: ManagedVec<u8>? = null;
    stats: H2DoHStats = H2DoHStats.zero();

    pub static fn init(peer_addr: DnsAddr): H2DoHConnection {
        return H2DoHConnection {
            peer_addr: peer_addr,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.streams != null) {
            let i: usize = 0;
            while (i < _.streams.?.items.len) {
                _.streams.?.items[i].deinit(alloc);
                i += 1;
            }
            _.streams.?.deinit();
            _.streams = null;
        }
        if (_.out_frames != null) {
            _.out_frames.?.deinit();
            _.out_frames = null;
        }
    }

    pub fn isDraining(): bool { return _.draining; }
    pub fn activeStreamCount(): usize {
        if (_.streams == null) { return 0; }
        return _.streams.?.items.len;
    }
    pub fn getStats(): H2DoHStats { return _.stats; }
    pub fn outBufferSlice(): []const u8 {
        if (_.out_frames == null) { return &.{}; }
        return _.out_frames.?.items;
    }

    fn appendOutFrames(*_, alloc: std.mem.Allocator, data: []const u8): ProtoErr!void {
        if (_.out_frames == null) {
            _.out_frames = ManagedVec<u8>.init(alloc);
        }
        _.out_frames.?.appendSlice(data) catch return error.OutOfMemory;
    }

    /// Queue the 24-byte HTTP/2 client preface + initial SETTINGS frame.
    pub fn initiateHandshake(*_, alloc: std.mem.Allocator): ProtoErr!void {
        if (_.preface_sent) {
            return;
        }
        _.appendOutFrames(alloc, H2_CLIENT_PREFACE)?;
        const settings_frame = _.local_settings.encodeSettingsFrame(alloc)?;
        defer { unsafe { alloc.free(settings_frame); } }
        _.appendOutFrames(alloc, settings_frame)?;
        _.preface_sent = true;
    }

    /// Open a new client-initiated odd HTTP/2 stream for a DoH POST payload and queue
    /// its HEADERS + DATA frames (splitting DATA across `remote_settings.max_frame_size`).
    pub fn openPostStream(
        *_,
        alloc: std.mem.Allocator,
        original_dns_id: u16,
        dns_payload: []const u8,
    ): ProtoErr!u32 {
        if (_.draining) {
            return error.Canceled;
        }
        if ((_.activeStreamCount() as u32) >= _.remote_settings.max_concurrent_streams) {
            return error.Busy;
        }
        if ((dns_payload.len as i64) > _.conn_send_window) {
            return error.Busy;
        }
        const sid = _.next_stream_id;
        _.next_stream_id += 2;

        let st = H2DoHStream.init(sid, original_dns_id, _.remote_settings.initial_window_size);
        st.consumeSendWindow(dns_payload.len)?;
        _.conn_send_window -= dns_payload.len as i64;

        // Emit minimal HEADERS frame (END_HEADERS) with static HPACK-lite marker bytes
        const hdr_payload = "POST /dns-query application/dns-message";
        const h_hdr = H2DoHFrameHeader.init(
            hdr_payload.len as u32,
            H2DoHFrameType.Headers,
            H2_FLAG_END_HEADERS,
            sid,
        )?;
        const hb = h_hdr.toBytes();
        _.appendOutFrames(alloc, hb[0..9])?;
        _.appendOutFrames(alloc, hdr_payload)?;

        // Emit DATA frame(s) respecting remote max_frame_size
        const max_chunk = _.remote_settings.max_frame_size as usize;
        let offset: usize = 0;
        while (offset < dns_payload.len) {
            const rem = dns_payload.len - offset;
            const chunk_len = if (rem > max_chunk) max_chunk else rem;
            const is_last = (offset + chunk_len) >= dns_payload.len;
            const d_flags: u8 = if (is_last) H2_FLAG_END_STREAM else 0;
            const d_hdr = H2DoHFrameHeader.init(chunk_len as u32, H2DoHFrameType.Data, d_flags, sid)?;
            const db = d_hdr.toBytes();
            _.appendOutFrames(alloc, db[0..9])?;
            _.appendOutFrames(alloc, dns_payload[offset..(offset + chunk_len)])?;
            _.stats.data_frames_sent += 1;
            offset += chunk_len;
        }

        st.markEndStreamLocal();
        if (_.streams == null) {
            _.streams = ManagedVec<H2DoHStream>.init(alloc);
        }
        _.streams.?.push(st) catch {
            st.deinit(alloc);
            return error.OutOfMemory;
        };
        _.stats.streams_opened += 1;
        return sid;
    }

    /// Queue an HTTP/2 PING frame (8-byte opaque payload) for connection keepalive / RTT probing.
    pub fn sendPing(*_, alloc: std.mem.Allocator, opaque_data: [8]u8, is_ack: bool): ProtoErr!void {
        const flags: u8 = if (is_ack) H2_FLAG_ACK else 0;
        const hdr = H2DoHFrameHeader.init(8, H2DoHFrameType.Ping, flags, 0)?;
        const hb = hdr.toBytes();
        _.appendOutFrames(alloc, hb[0..9])?;
        _.appendOutFrames(alloc, opaque_data[0..8])?;
        if (is_ack) {
            _.stats.pings_acked += 1;
        } else {
            _.stats.pings_sent += 1;
        }
    }

    /// Queue an HTTP/2 GOAWAY frame initiating graceful connection draining.
    pub fn sendGoAway(*_, alloc: std.mem.Allocator, last_stream_id: u32, error_code: H2DoHErrorCode): ProtoErr!void {
        const hdr = H2DoHFrameHeader.init(8, H2DoHFrameType.GoAway, 0, 0)?;
        const hb = hdr.toBytes();
        let payload: [8]u8 = [0; 8];
        * = writeU32BE(payload[0..4], 0, last_stream_id & 0x7FFFFFFF);
        * = writeU32BE(payload[4..8], 0, error_code.toU32());
        _.appendOutFrames(alloc, hb[0..9])?;
        _.appendOutFrames(alloc, payload[0..8])?;
        _.draining = true;
    }

    /// Queue a WINDOW_UPDATE frame for either the connection (`stream_id == 0`) or a specific stream.
    pub fn sendWindowUpdate(*_, alloc: std.mem.Allocator, stream_id: u32, increment: u32): ProtoErr!void {
        if (increment == 0 || increment > 0x7FFFFFFF) {
            return error.FormError;
        }
        const hdr = H2DoHFrameHeader.init(4, H2DoHFrameType.WindowUpdate, 0, stream_id)?;
        const hb = hdr.toBytes();
        let payload: [4]u8 = [0; 4];
        * = writeU32BE(payload[0..4], 0, increment & 0x7FFFFFFF);
        _.appendOutFrames(alloc, hb[0..9])?;
        _.appendOutFrames(alloc, payload[0..4])?;
    }

    /// Process a single decoded HTTP/2 frame (`header` + `payload`).
    /// If a stream completes with `END_STREAM`, decodes and returns its `DnsResponse`.
    pub fn processIncomingFrame(
        *_,
        alloc: std.mem.Allocator,
        hdr: H2DoHFrameHeader,
        payload: []const u8,
    ): ProtoErr!(DnsResponse?) {
        switch (hdr.frame_type) {
            .Settings => {
                if (!hdr.isAck()) {
                    _.remote_settings.applyPayload(payload)?;
                    // Send SETTINGS ACK
                    const ack = H2DoHFrameHeader.init(0, H2DoHFrameType.Settings, H2_FLAG_ACK, 0)?;
                    const ab = ack.toBytes();
                    _.appendOutFrames(alloc, ab[0..9])?;
                }
                return null;
            },
            .Ping => {
                if (payload.len != 8) {
                    return error.FormError;
                }
                if (hdr.isAck()) {
                    _.stats.pings_acked += 1;
                } else {
                    let echo: [8]u8 = [0; 8];
                    let i: usize = 0;
                    while (i < 8) { echo[i] = payload[i]; i += 1; }
                    _.sendPing(alloc, echo, true)?;
                }
                return null;
            },
            .GoAway => {
                if (payload.len < 8) {
                    return error.FormError;
                }
                _.last_goaway_stream_id = (readU32BE(payload, 0) orelse 0) & 0x7FFFFFFF;
                _.draining = true;
                _.stats.goaway_received = true;
                return null;
            },
            .WindowUpdate => {
                if (payload.len != 4) {
                    return error.FormError;
                }
                const inc = (readU32BE(payload, 0) orelse 0) & 0x7FFFFFFF;
                if (inc == 0) { return error.FormError; }
                if (hdr.stream_id == 0) {
                    const next = _.conn_send_window + (inc as i64);
                    if (next > H2_MAX_WINDOW_SIZE) { return error.Overflow; }
                    _.conn_send_window = next;
                } else if (_.streams != null) {
                    let i: usize = 0;
                    while (i < _.streams.?.items.len) {
                        if (_.streams.?.items[i].stream_id == hdr.stream_id) {
                            _.streams.?.items[i].updateSendWindow(inc)?;
                            break;
                        }
                        i += 1;
                    }
                }
                return null;
            },
            .RstStream => {
                if (_.streams == null) { return null; }
                const code_raw = if (payload.len >= 4) (readU32BE(payload, 0) orelse 0) else 0;
                const code = H2DoHErrorCode.fromU32(code_raw);
                let i: usize = 0;
                while (i < _.streams.?.items.len) {
                    if (_.streams.?.items[i].stream_id == hdr.stream_id) {
                        _.streams.?.items[i].reset(code);
                        _.streams.?.items[i].deinit(alloc);
                        * = _.streams.?.orderedRemove(i);
                        _.stats.streams_reset += 1;
                        break;
                    }
                    i += 1;
                }
                return null;
            },
            .Data => {
                _.stats.data_frames_received += 1;
                if (_.streams == null) { return null; }
                let idx_opt: usize? = null;
                let i: usize = 0;
                while (i < _.streams.?.items.len) {
                    if (_.streams.?.items[i].stream_id == hdr.stream_id) {
                        idx_opt = i;
                        break;
                    }
                    i += 1;
                }
                const idx = idx_opt orelse return null;
                _.streams.?.items[idx].feedData(alloc, payload, hdr.hasEndStream())?;
                if (hdr.hasEndStream()) {
                    const orig_id = _.streams.?.items[idx].getOriginalDnsId();
                    let resp = DnsResponse.fromBuffer(alloc, _.streams.?.items[idx].recvBodySlice(), _.peer_addr, Protocol.Https)?;
                    resp.messageMut().setId(orig_id);
                    _.streams.?.items[idx].deinit(alloc);
                    * = _.streams.?.orderedRemove(idx);
                    _.stats.streams_completed += 1;
                    return resp;
                }
                return null;
            },
            else => return null,
        }
    }

    /// Clear and return all queued outbound HTTP/2 frame bytes.
    pub fn drainOutFrames(*_, alloc: std.mem.Allocator): ProtoErr![]u8 {
        if (_.out_frames == null) {
            return dupeBytes(alloc, "");
        }
        const slice = _.out_frames.?.toOwnedSlice() catch return error.OutOfMemory;
        return slice;
    }
}
