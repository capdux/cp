// Realtime Transport Layer: RFC 6455 WebSocket Frame Codec, SDP Parser/Builder,
// Reconnection Backoff State Machine & Realtime Tool Definition Serializer
// (1:1 port of ai@7.1.1 src/realtime/browser-realtime-live-websocket.ts,
// browser-realtime-webrtc.ts, get-realtime-tool-definitions.ts, realtime-attempt.ts).

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, stringifyJson, parseJson } from "./types.cp";
import { ToolSet } from "./tool.cp";
import { trimWhitespace, startsWith, currentTimeMs } from "./util.cp";
const std = @import("std");

// ============================================================================
// RFC 6455 WebSocket Frame Encoder & Decoder
// ============================================================================

pub enum WsOpcode {
    Continuation,
    Text,
    Binary,
    Close,
    Ping,
    Pong,
}

pub fn wsOpcodeByte(op: WsOpcode): u8 {
    switch (op) {
        .Continuation => return 0x0,
        .Text => return 0x1,
        .Binary => return 0x2,
        .Close => return 0x8,
        .Ping => return 0x9,
        .Pong => return 0xA,
    }
}

pub fn parseWsOpcode(b: u8): WsOpcode? {
    switch (b & 0x0F) {
        0x0 => return .Continuation,
        0x1 => return .Text,
        0x2 => return .Binary,
        0x8 => return .Close,
        0x9 => return .Ping,
        0xA => return .Pong,
        else => return null,
    }
}

pub struct WsFrame {
    fin: bool = true,
    opcode: WsOpcode = .Text,
    masked: bool = false,
    mask_key: [4]u8 = [0, 0, 0, 0],
    payload: []const u8 = [],
}

pub fn encodeWsFrame(allocator: std.mem.Allocator, frame: WsFrame): ![]u8 {
    let header_len: usize = 2;
    if (frame.payload.len >= 126 && frame.payload.len <= 65535) {
        header_len += 2;
    } else if (frame.payload.len > 65535) {
        header_len += 8;
    }
    if (frame.masked) header_len += 4;

    let out = try unsafe { allocator.alloc(u8, header_len + frame.payload.len) };
    let b0: u8 = (if (frame.fin) @as(u8, 0x80) else 0) | wsOpcodeByte(frame.opcode);
    out[0] = b0;

    let mask_bit: u8 = if (frame.masked) 0x80 else 0;
    let pos: usize = 2;
    if (frame.payload.len < 126) {
        out[1] = mask_bit | @as(u8, @intCast(frame.payload.len));
    } else if (frame.payload.len <= 65535) {
        out[1] = mask_bit | 126;
        std.mem.writeInt(u16, out[2..4], @intCast(frame.payload.len), .big);
        pos = 4;
    } else {
        out[1] = mask_bit | 127;
        std.mem.writeInt(u64, out[2..10], @intCast(frame.payload.len), .big);
        pos = 10;
    }

    if (frame.masked) {
        @memcpy(out[pos .. pos + 4], &frame.mask_key);
        pos += 4;
        let i: usize = 0;
        while (i < frame.payload.len) {
            out[pos + i] = frame.payload[i] ^ frame.mask_key[i % 4];
            i += 1;
        }
    } else if (frame.payload.len > 0) {
        @memcpy(out[pos .. pos + frame.payload.len], frame.payload);
    }
    return out;
}

pub struct DecodedWsFrame {
    frame: WsFrame,
    bytes_consumed: usize,
}

pub fn decodeWsFrame(allocator: std.mem.Allocator, raw: []const u8): !DecodedWsFrame {
    if (raw.len < 2) return error.IncompleteWsFrame;
    let fin = (raw[0] & 0x80) != 0;
    let opcode = parseWsOpcode(raw[0]) orelse return error.InvalidWsOpcode;
    let masked = (raw[1] & 0x80) != 0;
    let len_code = raw[1] & 0x7F;

    let pos: usize = 2;
    let payload_len: usize = len_code;
    if (len_code == 126) {
        if (raw.len < 4) return error.IncompleteWsFrame;
        payload_len = std.mem.readInt(u16, raw[2..4], .big);
        pos = 4;
    } else if (len_code == 127) {
        if (raw.len < 10) return error.IncompleteWsFrame;
        payload_len = @intCast(std.mem.readInt(u64, raw[2..10], .big));
        pos = 10;
    }

    let mask_key: [4]u8 = [0, 0, 0, 0];
    if (masked) {
        if (raw.len < pos + 4) return error.IncompleteWsFrame;
        @memcpy(&mask_key, raw[pos .. pos + 4]);
        pos += 4;
    }

    if (raw.len < pos + payload_len) return error.IncompleteWsFrame;
    let payload = try unsafe { allocator.alloc(u8, payload_len) };
    if (masked) {
        let i: usize = 0;
        while (i < payload_len) {
            payload[i] = raw[pos + i] ^ mask_key[i % 4];
            i += 1;
        }
    } else if (payload_len > 0) {
        @memcpy(payload, raw[pos .. pos + payload_len]);
    }

    return DecodedWsFrame{
        frame: WsFrame{
            fin: fin,
            opcode: opcode,
            masked: masked,
            mask_key: mask_key,
            payload: payload,
        },
        bytes_consumed: pos + payload_len,
    };
}

// ============================================================================
// Minimal SDP (Session Description Protocol) Parser for WebRTC Realtime Audio
// ============================================================================

pub struct SdpSummary {
    version: string = "0",
    session_name: string = "-",
    has_audio: bool = false,
    has_data_channel: bool = false,
    ice_ufrag: string = "",
    fingerprint: string = "",
}

pub fn parseSdpSummary(sdp: string): SdpSummary {
    let summary = SdpSummary{};
    let start: usize = 0;
    let i: usize = 0;
    while (i <= sdp.len) {
        if (i == sdp.len || sdp[i] == '\n') {
            let line = trimWhitespace(sdp[start..i]);
            if (startsWith(line, "v=")) {
                summary.version = line[2..];
            } else if (startsWith(line, "s=")) {
                summary.session_name = line[2..];
            } else if (startsWith(line, "m=audio")) {
                summary.has_audio = true;
            } else if (startsWith(line, "m=application")) {
                summary.has_data_channel = true;
            } else if (startsWith(line, "a=ice-ufrag:")) {
                summary.ice_ufrag = line[12..];
            } else if (startsWith(line, "a=fingerprint:")) {
                summary.fingerprint = line[14..];
            }
            start = i + 1;
        }
        i += 1;
    }
    return summary;
}

// ============================================================================
// Realtime Reconnection Backoff State Machine & Tool Definitions Serializer
// ============================================================================

pub struct ReconnectPolicy {
    max_attempts: usize = 5,
    base_delay_ms: u64 = 500,
    max_delay_ms: u64 = 30000,
    attempts_used: usize = 0,

    pub fn nextDelayMs(*_): u64? {
        if (_.attempts_used >= _.max_attempts) return null;
        let shift: u6 = if (_.attempts_used < 10) @intCast(_.attempts_used) else 10;
        let delay = _.base_delay_ms * (@as(u64, 1) << shift);
        _.attempts_used += 1;
        return if (delay > _.max_delay_ms) _.max_delay_ms else delay;
    }

    pub fn reset(*_) {
        _.attempts_used = 0;
    }
}

pub fn getRealtimeToolDefinitionsJson(allocator: std.mem.Allocator, tools: *const ToolSet): !string {
    let arr = try unsafe { allocator.alloc(JSONValue, tools.tools.items.len) };
    let i: usize = 0;
    while (i < tools.tools.items.len) {
        let t = tools.tools.items[i];
        let spec = try t.toModelToolSpec(allocator);
        let params_jv = parseJson(allocator, spec.input_schema_json) catch JSONValue.nil();
        let e = try unsafe { allocator.alloc(JSONEntry, 4) };
        e[0] = JSONEntry{ key: "type", value: JSONValue.fromString("function") };
        e[1] = JSONEntry{ key: "name", value: JSONValue.fromString(spec.name) };
        e[2] = JSONEntry{ key: "description", value: JSONValue.fromString(spec.description) };
        e[3] = JSONEntry{ key: "parameters", value: params_jv };
        arr[i] = JSONValue.fromObject(e);
        i += 1;
    }
    return try stringifyJson(allocator, JSONValue.fromArray(arr));
}
