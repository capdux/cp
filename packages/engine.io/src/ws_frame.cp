// packages/engine.io/src/ws_frame.cp
// RFC 6455 WebSocket frame codec & RFC 7692 permessage-deflate extension
// negotiation helpers for Engine.IO WebSocket transport.

import { trim } from "cap:ascii";

const std = @import("std");

pub const WsOpcode = enum(u4) {
    continuation = 0x0,
    text = 0x1,
    binary = 0x2,
    close = 0x8,
    ping = 0x9,
    pong = 0xA,

    pub fn isControl(): bool {
        return @intFromEnum(_) >= 0x8;
    }

    pub fn fromByte(b: u8): WsOpcode? {
        return switch (b & 0x0F) {
            0x0 => .continuation,
            0x1 => .text,
            0x2 => .binary,
            0x8 => .close,
            0x9 => .ping,
            0xA => .pong,
            else => null,
        };
    }
};

pub const WsCloseCode = enum(u16) {
    normal = 1000,
    going_away = 1001,
    protocol_error = 1002,
    unsupported_data = 1003,
    no_status = 1005,
    abnormal = 1006,
    invalid_payload = 1007,
    policy_violation = 1008,
    message_too_big = 1009,
    mandatory_ext = 1010,
    internal_error = 1011,
};

pub const WsFrame = struct {
    fin: bool = true,
    rsv1: bool = false,
    opcode: WsOpcode = .text,
    masked: bool = false,
    mask_key: [4]u8 = [0, 0, 0, 0],
    payload: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.payload);
    }
};

pub const WsParseResult = struct {
    frame: WsFrame,
    bytes_consumed: usize,
};

pub fn parseWsFrame(alloc: std.mem.Allocator, data: []const u8, max_payload: usize): !WsParseResult? {
    if (data.len < 2) return null;
    const b0 = data[0];
    const b1 = data[1];
    const fin = (b0 & 0x80) != 0;
    const rsv1 = (b0 & 0x40) != 0;
    const opcode = WsOpcode.fromByte(b0) orelse return error.InvalidOpcode;
    const masked = (b1 & 0x80) != 0;
    let payload_len: u64 = u64(b1 & 0x7F);
    let offset: usize = 2;

    if (payload_len == 126) {
        if (data.len < offset + 2) return null;
        payload_len = (u64(data[offset]) << 8) | u64(data[offset + 1]);
        offset += 2;
    } else if (payload_len == 127) {
        if (data.len < offset + 8) return null;
        payload_len = 0;
        for (i of 0..8) {
            payload_len = (payload_len << 8) | u64(data[offset + i]);
        }
        offset += 8;
    }

    if (payload_len > u64(max_payload)) return error.MessageTooBig;

    let mask_key: [4]u8 = [0, 0, 0, 0];
    if (masked) {
        if (data.len < offset + 4) return null;
        for (i of 0..4) {
            mask_key[i] = data[offset + i];
        }
        offset += 4;
    }

    const plen = usize(payload_len);
    if (data.len < offset + plen) return null;

    let payload = try alloc.alloc(u8, plen);
    errdefer alloc.free(payload);
    @memcpy(payload, data[offset .. offset + plen]);
    if (masked) {
        for (i of 0..plen) {
            payload[i] ^= mask_key[i & 3];
        }
    }

    return .{
        frame: .{
            fin: fin,
            rsv1: rsv1,
            opcode: opcode,
            masked: masked,
            mask_key: mask_key,
            payload: payload,
        },
        bytes_consumed: offset + plen,
    };
}

pub fn encodeWsFrame(alloc: std.mem.Allocator, opcode: WsOpcode, payload: []const u8, fin: bool, mask_key: ([4]u8)?): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let b0: u8 = @intFromEnum(opcode);
    if (fin) b0 |= 0x80;
    try out.append(alloc, b0);

    const mask_bit: u8 = if (mask_key != null) 0x80 else 0x00;
    if (payload.len < 126) {
        try out.append(alloc, mask_bit | @as(u8, @truncate(payload.len)));
    } else if (payload.len <= 65535) {
        try out.append(alloc, mask_bit | 126);
        try out.append(alloc, @as(u8, @truncate(payload.len >> 8)));
        try out.append(alloc, @as(u8, @truncate(payload.len)));
    } else {
        try out.append(alloc, mask_bit | 127);
        const len64 = u64(payload.len);
        for (i of 0..8) {
            const shift: u6 = @truncate((7 - i) * 8);
            try out.append(alloc, @as(u8, @truncate(len64 >> shift)));
        }
    }

    if (mk := mask_key) {
        try out.appendSlice(alloc, mk[0..]);
        for (i of 0..payload.len) {
            try out.append(alloc, payload[i] ^ mk[i & 3]);
        }
    } else {
        try out.appendSlice(alloc, payload);
    }
    return try out.toOwnedSlice(alloc);
}

pub fn encodeWsClosePayload(alloc: std.mem.Allocator, code: WsCloseCode, reason: []const u8): ![]u8 {
    let out = try alloc.alloc(u8, 2 + reason.len);
    const c = @intFromEnum(code);
    out[0] = @as(u8, @truncate(c >> 8));
    out[1] = @as(u8, @truncate(c));
    if (reason.len > 0) @memcpy(out[2..], reason);
    return out;
}

pub const PerMessageDeflateConfig = struct {
    enabled: bool = true,
    threshold: usize = 1024,
    server_no_context_takeover: bool = true,
    client_no_context_takeover: bool = true,
    server_max_window_bits: u8 = 15,
    client_max_window_bits: u8 = 15,
};

pub const PerMessageDeflateNegotiation = struct {
    accepted: bool = false,
    server_no_context_takeover: bool = false,
    client_no_context_takeover: bool = false,
    server_max_window_bits: u8 = 15,
    client_max_window_bits: u8 = 15,

    pub fn formatHeader(alloc: std.mem.Allocator): ![]u8 {
        if (!_.accepted) return try alloc.dupe(u8, "");
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "permessage-deflate");
        if (_.server_no_context_takeover) {
            try out.appendSlice(alloc, "; server_no_context_takeover");
        }
        if (_.client_no_context_takeover) {
            try out.appendSlice(alloc, "; client_no_context_takeover");
        }
        if (_.server_max_window_bits < 15) {
            let buf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "; server_max_window_bits={d}", .{_.server_max_window_bits}) catch "";
            try out.appendSlice(alloc, s);
        }
        if (_.client_max_window_bits < 15) {
            let buf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "; client_max_window_bits={d}", .{_.client_max_window_bits}) catch "";
            try out.appendSlice(alloc, s);
        }
        return try out.toOwnedSlice(alloc);
    }
};

pub fn negotiatePerMessageDeflate(client_header: ([]const u8)?, cfg: PerMessageDeflateConfig): PerMessageDeflateNegotiation {
    if (!cfg.enabled) return .{};
    const hdr = client_header orelse return .{};
    if (std.mem.indexOf(u8, hdr, "permessage-deflate") == null) return .{};

    let neg = PerMessageDeflateNegotiation{
        accepted: true,
        server_no_context_takeover: cfg.server_no_context_takeover,
        client_no_context_takeover: cfg.client_no_context_takeover,
        server_max_window_bits: cfg.server_max_window_bits,
        client_max_window_bits: cfg.client_max_window_bits,
    };

    let it = std.mem.splitScalar(u8, hdr, ';');
    while (part := it.next()) {
        const p = trim(part);
        if (std.mem.eql(u8, p, "server_no_context_takeover")) {
            neg.server_no_context_takeover = true;
        } else if (std.mem.eql(u8, p, "client_no_context_takeover")) {
            neg.client_no_context_takeover = true;
        } else if (std.mem.startsWith(u8, p, "server_max_window_bits=")) {
            const v = std.fmt.parseInt(u8, p["server_max_window_bits=".len..], 10) catch 15;
            if (v >= 8 and v <= 15) neg.server_max_window_bits = @min(neg.server_max_window_bits, v);
        } else if (std.mem.startsWith(u8, p, "client_max_window_bits=")) {
            const v = std.fmt.parseInt(u8, p["client_max_window_bits=".len..], 10) catch 15;
            if (v >= 8 and v <= 15) neg.client_max_window_bits = @min(neg.client_max_window_bits, v);
        }
    }
    return neg;
}
