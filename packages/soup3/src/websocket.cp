// packages/soup3/src/websocket.cp — RFC 6455 WebSocket Frame Codec, Handshake, Deflate Extension & Connection

const std = @import("std");
import {
    WebsocketCloseCode,
    WebsocketConnectionType,
    WebsocketDataType,
    WebsocketState,
    MessageHeadersType,
    SoupErr,
} from "./enums_flags.cp";
import { Uri, appendSlice } from "./uri_functions.cp";
import { MessageHeaders } from "./message_headers.cp";
import { base64Encode } from "./auth.cp";

pub const WS_GUID: []const u8 = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
pub const WS_DEFAULT_MAX_PAYLOAD: u64 = 128 * 1024;

pub enum WebsocketOpcode: u4 {
    Continuation = 0x0,
    Text = 0x1,
    Binary = 0x2,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,
}

pub fn websocketOpcodeFromU4(v: u4): (WebsocketOpcode)? {
    switch (v) {
        0x0 => return WebsocketOpcode.Continuation,
        0x1 => return WebsocketOpcode.Text,
        0x2 => return WebsocketOpcode.Binary,
        0x8 => return WebsocketOpcode.Close,
        0x9 => return WebsocketOpcode.Ping,
        0xA => return WebsocketOpcode.Pong,
        else => return null,
    }
}

// RFC 6455 Sec-WebSocket-Accept = Base64(SHA-1(key + WS_GUID))
pub fn computeWebsocketAccept(client_key: []const u8, out_buf: []u8): []const u8 {
    let sha1 = std.crypto.hash.Sha1.init(.{});
    sha1.update(client_key);
    sha1.update(WS_GUID);
    let digest: [20]u8 = std.mem.zeroes([20]u8);
    sha1.final(&digest);
    return base64Encode(digest[0..], out_buf);
}

pub fn buildClientHandshakeHeaders(
    hdrs: *MessageHeaders,
    host: []const u8,
    ws_key: []const u8,
    origin: []const u8,
    protocol: []const u8,
): !void {
    try hdrs.setHeader("Host", host);
    try hdrs.setHeader("Upgrade", "websocket");
    try hdrs.setHeader("Connection", "Upgrade");
    try hdrs.setHeader("Sec-WebSocket-Key", ws_key);
    try hdrs.setHeader("Sec-WebSocket-Version", "13");
    if (origin.len > 0) {
        try hdrs.setHeader("Origin", origin);
    }
    if (protocol.len > 0) {
        try hdrs.setHeader("Sec-WebSocket-Protocol", protocol);
    }
}

pub fn verifyServerHandshakeHeaders(hdrs: MessageHeaders, expected_key: []const u8): bool {
    const upg = hdrs.getOne("Upgrade") orelse return false;
    if (!std.ascii.eqlIgnoreCase(upg, "websocket")) { return false; }
    if (!hdrs.headerContainsToken("Connection", "upgrade")) { return false; }
    const accept = hdrs.getOne("Sec-WebSocket-Accept") orelse return false;
    let abuf: [64]u8 = std.mem.zeroes([64]u8);
    const expected = computeWebsocketAccept(expected_key, abuf[0..]);
    return std.mem.eql(u8, accept, expected);
}

// RFC 7692 permessage-deflate extension
pub struct WebsocketExtensionDeflate {
    pub enabled: bool;
    pub client_no_context_takeover: bool;
    pub server_no_context_takeover: bool;
    pub client_max_window_bits: u8;
    pub server_max_window_bits: u8;

    pub static fn init(): WebsocketExtensionDeflate {
        return WebsocketExtensionDeflate {
            enabled: false,
            client_no_context_takeover: false,
            server_no_context_takeover: false,
            client_max_window_bits: 15,
            server_max_window_bits: 15,
        };
    }

    pub fn configureFromHeader(*_, header: []const u8): bool {
        if (std.mem.indexOf(u8, header, "permessage-deflate") == null) {
            return false;
        }
        _.enabled = true;
        if (std.mem.indexOf(u8, header, "client_no_context_takeover") != null) {
            _.client_no_context_takeover = true;
        }
        if (std.mem.indexOf(u8, header, "server_no_context_takeover") != null) {
            _.server_no_context_takeover = true;
        }
        return true;
    }

    pub fn requestHeader(buf: []u8): []const u8 {
        let w: usize = 0;
        w = appendSlice(buf, w, "permessage-deflate");
        if (_.client_no_context_takeover) {
            w = appendSlice(buf, w, "; client_no_context_takeover");
        }
        if (_.server_no_context_takeover) {
            w = appendSlice(buf, w, "; server_no_context_takeover");
        }
        return buf[0..w];
    }
}

pub struct WebsocketFrame {
    pub fin: bool;
    pub rsv1: bool;
    pub opcode: WebsocketOpcode;
    pub masked: bool;
    pub mask_key: [4]u8;
    pub payload: []u8;
    pub allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        if (_.payload.len > 0) {
            unsafe { _.allocator.free(_.payload); }
        }
        _.payload = &.{};
    }

    pub static fn encode(
        allocator: std.mem.Allocator,
        fin: bool,
        opcode: WebsocketOpcode,
        payload: []const u8,
        masked: bool,
        mask_key: [4]u8,
    ): ![]u8 {
        let hdr_len: usize = 2;
        if (payload.len >= 126 && payload.len <= 65535) {
            hdr_len = hdr_len + 2;
        } else if (payload.len > 65535) {
            hdr_len = hdr_len + 8;
        }
        if (masked) { hdr_len = hdr_len + 4; }

        let out = try unsafe { allocator.alloc(u8, hdr_len + payload.len) };
        const b0: u8 = (if (fin) @as(u8, 0x80) else @as(u8, 0)) | @as(u8, @intFromEnum(opcode));
        out[0] = b0;

        let pos: usize = 2;
        const mask_bit: u8 = if (masked) 0x80 else 0x00;
        if (payload.len < 126) {
            out[1] = mask_bit | @as(u8, @intCast(payload.len));
        } else if (payload.len <= 65535) {
            out[1] = mask_bit | 126;
            std.mem.writeInt(u16, out[2..4], @intCast(payload.len), .big);
            pos = 4;
        } else {
            out[1] = mask_bit | 127;
            std.mem.writeInt(u64, out[2..10], @intCast(payload.len), .big);
            pos = 10;
        }
        if (masked) {
            out[pos] = mask_key[0];
            out[pos + 1] = mask_key[1];
            out[pos + 2] = mask_key[2];
            out[pos + 3] = mask_key[3];
            pos = pos + 4;
        }
        let i: usize = 0;
        while (i < payload.len) {
            if (masked) {
                out[pos + i] = payload[i] ^ mask_key[i & 3];
            } else {
                out[pos + i] = payload[i];
            }
            i = i + 1;
        }
        return out;
    }

    pub static fn decode(allocator: std.mem.Allocator, raw: []const u8, max_payload: u64): !WebsocketFrame {
        if (raw.len < 2) { return SoupErr.InvalidWebsocketFrame; }
        const b0 = raw[0];
        const b1 = raw[1];
        const fin = (b0 & 0x80) != 0;
        const rsv1 = (b0 & 0x40) != 0;
        const op_u4: u4 = @intCast(b0 & 0x0F);
        const opcode = websocketOpcodeFromU4(op_u4) orelse return SoupErr.InvalidWebsocketFrame;
        const masked = (b1 & 0x80) != 0;
        let payload_len: u64 = @as(u64, b1 & 0x7F);
        let pos: usize = 2;

        if (payload_len == 126) {
            if (raw.len < 4) { return SoupErr.InvalidWebsocketFrame; }
            payload_len = @as(u64, std.mem.readInt(u16, raw[2..4], .big));
            pos = 4;
        } else if (payload_len == 127) {
            if (raw.len < 10) { return SoupErr.InvalidWebsocketFrame; }
            payload_len = std.mem.readInt(u64, raw[2..10], .big);
            pos = 10;
        }
        if (max_payload > 0 && payload_len > max_payload) {
            return SoupErr.PayloadTooLarge;
        }
        let mkey: [4]u8 = std.mem.zeroes([4]u8);
        if (masked) {
            if (raw.len < pos + 4) { return SoupErr.InvalidWebsocketFrame; }
            mkey[0] = raw[pos];
            mkey[1] = raw[pos + 1];
            mkey[2] = raw[pos + 2];
            mkey[3] = raw[pos + 3];
            pos = pos + 4;
        }
        const plen: usize = @intCast(payload_len);
        if (raw.len < pos + plen) { return SoupErr.InvalidWebsocketFrame; }
        let buf = try unsafe { allocator.alloc(u8, plen) };
        let i: usize = 0;
        while (i < plen) {
            if (masked) {
                buf[i] = raw[pos + i] ^ mkey[i & 3];
            } else {
                buf[i] = raw[pos + i];
            }
            i = i + 1;
        }
        return WebsocketFrame {
            fin: fin,
            rsv1: rsv1,
            opcode: opcode,
            masked: masked,
            mask_key: mkey,
            payload: buf,
            allocator: allocator,
        };
    }
}

pub struct WebsocketConnection {
    pub uri: Uri;
    pub origin: []const u8;
    pub protocol: []const u8;
    pub conn_type: WebsocketConnectionType;
    pub state: WebsocketState;
    pub close_code: u16;
    pub close_reason: []const u8;
    pub max_incoming_payload_size: u64;
    pub keepalive_interval: u32;
    pub deflate: WebsocketExtensionDeflate;
    pub frames_sent: u64;
    pub frames_received: u64;
    pub mask_counter: u32;

    pub static fn init(uri: Uri, conn_type: WebsocketConnectionType, origin: []const u8, protocol: []const u8): WebsocketConnection {
        return WebsocketConnection {
            uri: uri,
            origin: origin,
            protocol: protocol,
            conn_type: conn_type,
            state: WebsocketState.Open,
            close_code: 0,
            close_reason: "",
            max_incoming_payload_size: WS_DEFAULT_MAX_PAYLOAD,
            keepalive_interval: 0,
            deflate: WebsocketExtensionDeflate.init(),
            frames_sent: 0,
            frames_received: 0,
            mask_counter: 0x37FA213D,
        };
    }

    pub fn getState(): WebsocketState { return _.state; }
    pub fn getConnectionType(): WebsocketConnectionType { return _.conn_type; }
    pub fn getCloseCode(): u16 { return _.close_code; }
    pub fn getCloseData(): []const u8 { return _.close_reason; }
    pub fn setMaxIncomingPayloadSize(*_, sz: u64) { _.max_incoming_payload_size = sz; }
    pub fn getMaxIncomingPayloadSize(): u64 { return _.max_incoming_payload_size; }
    pub fn setKeepaliveInterval(*_, secs: u32) { _.keepalive_interval = secs; }
    pub fn getKeepaliveInterval(): u32 { return _.keepalive_interval; }

    pub fn nextMaskKey(*_): [4]u8 {
        _.mask_counter = _.mask_counter *% 1664525 +% 1013904223;
        let k: [4]u8 = std.mem.zeroes([4]u8);
        std.mem.writeInt(u32, k[0..4], _.mask_counter, .big);
        return k;
    }

    pub fn encodeText(*_, allocator: std.mem.Allocator, text: []const u8): ![]u8 {
        const masked = _.conn_type == WebsocketConnectionType.Client;
        const mkey = _.nextMaskKey();
        _.frames_sent = _.frames_sent + 1;
        return WebsocketFrame.encode(allocator, true, WebsocketOpcode.Text, text, masked, mkey);
    }

    pub fn encodeBinary(*_, allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        const masked = _.conn_type == WebsocketConnectionType.Client;
        const mkey = _.nextMaskKey();
        _.frames_sent = _.frames_sent + 1;
        return WebsocketFrame.encode(allocator, true, WebsocketOpcode.Binary, data, masked, mkey);
    }

    pub fn encodePing(*_, allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        const masked = _.conn_type == WebsocketConnectionType.Client;
        const mkey = _.nextMaskKey();
        _.frames_sent = _.frames_sent + 1;
        return WebsocketFrame.encode(allocator, true, WebsocketOpcode.Ping, data, masked, mkey);
    }

    pub fn encodeClose(*_, allocator: std.mem.Allocator, code: WebsocketCloseCode, reason: []const u8): ![]u8 {
        _.state = WebsocketState.Closing;
        _.close_code = @intFromEnum(code);
        _.close_reason = reason;
        let pbuf: [128]u8 = std.mem.zeroes([128]u8);
        std.mem.writeInt(u16, pbuf[0..2], @intFromEnum(code), .big);
        const rlen = if (reason.len < 123) reason.len else 123;
        @memcpy(pbuf[2..(2 + rlen)], reason[0..rlen]);
        const masked = _.conn_type == WebsocketConnectionType.Client;
        const mkey = _.nextMaskKey();
        _.frames_sent = _.frames_sent + 1;
        return WebsocketFrame.encode(allocator, true, WebsocketOpcode.Close, pbuf[0..(2 + rlen)], masked, mkey);
    }

    pub fn receiveFrame(*_, allocator: std.mem.Allocator, raw: []const u8): !WebsocketFrame {
        const frame = try WebsocketFrame.decode(allocator, raw, _.max_incoming_payload_size);
        _.frames_received = _.frames_received + 1;
        if (frame.opcode == WebsocketOpcode.Close) {
            if (frame.payload.len >= 2) {
                _.close_code = std.mem.readInt(u16, frame.payload[0..2], .big);
            }
            _.state = WebsocketState.Closed;
        }
        return frame;
    }
}
