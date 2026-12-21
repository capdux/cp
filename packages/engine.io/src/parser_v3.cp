// packages/engine.io/src/parser_v3.cp
// Engine.IO v3 legacy protocol parser (allowEIO3 compatibility):
// packet encoding/decoding, base64 packets, length-prefixed text payloads,
// binary framed payloads, and UTF-8 / UCS-2 helpers.

import { Packet, PacketType, BinaryType, ERROR_PACKET } from "engine.io-parser";
import { Base64 } from "cap:encoding";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const PROTOCOL_V3: u8 = 3;

pub fn packetTypeToV3Char(pt: PacketType): u8? {
    return switch (pt) {
        .open => '0',
        .close => '1',
        .ping => '2',
        .pong => '3',
        .message => '4',
        .upgrade => '5',
        .noop => '6',
        .error_type => null,
    };
}

pub fn packetTypeFromV3Char(c: u8): PacketType? {
    return switch (c) {
        '0' => .open,
        '1' => .close,
        '2' => .ping,
        '3' => .pong,
        '4' => .message,
        '5' => .upgrade,
        '6' => .noop,
        else => null,
    };
}

pub fn packetTypeToV3Byte(pt: PacketType): u8? {
    return switch (pt) {
        .open => 0,
        .close => 1,
        .ping => 2,
        .pong => 3,
        .message => 4,
        .upgrade => 5,
        .noop => 6,
        .error_type => null,
    };
}

pub fn packetTypeFromV3Byte(b: u8): PacketType? {
    return switch (b) {
        0 => .open,
        1 => .close,
        2 => .ping,
        3 => .pong,
        4 => .message,
        5 => .upgrade,
        6 => .noop,
        else => null,
    };
}

pub const V3Encoded = union(enum) {
    text: []u8,
    binary: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .text => |t| unsafe { alloc.free(t) },
            .binary => |b| unsafe { alloc.free(b) },
        }
    }
};

pub fn encodePacketV3(alloc: std.mem.Allocator, pkt: Packet, supportsBinary: bool): !V3Encoded {
    const ch = packetTypeToV3Char(pkt.packetType) orelse return error.InvalidPacketType;
    switch (pkt.data) {
        .none => {
            let out = try unsafe { alloc.alloc(u8, 1) };
            out[0] = ch;
            return .{ .text = out };
        },
        .text => |t| {
            let out = try unsafe { alloc.alloc(u8, 1 + t.len) };
            out[0] = ch;
            @memcpy(out[1..], t);
            return .{ .text = out };
        },
        .binary => |b| {
            if (supportsBinary) {
                const type_byte = packetTypeToV3Byte(pkt.packetType) orelse return error.InvalidPacketType;
                let out = try unsafe { alloc.alloc(u8, 1 + b.len) };
                out[0] = type_byte;
                @memcpy(out[1..], b);
                return .{ .binary = out };
            } else {
                return .{ .text = try encodeBase64PacketV3(alloc, pkt) };
            }
        },
    }
}

pub fn encodeBase64PacketV3(alloc: std.mem.Allocator, pkt: Packet): ![]u8 {
    const ch = packetTypeToV3Char(pkt.packetType) orelse return error.InvalidPacketType;
    const raw: []const u8 = switch (pkt.data) {
        .none => "",
        .text => |t| t,
        .binary => |b| b,
    };
    const b64_len = ((raw.len + 2) / 3) * 4;
    let out = try unsafe { alloc.alloc(u8, 2 + b64_len) };
    errdefer { unsafe { alloc.free(out); } }
    out[0] = 'b';
    out[1] = ch;
    const enc_len = Base64.encode(out[2..], raw);
    if (2 + enc_len == out.len) return out;
    const exact = try unsafe { alloc.dupe(u8, out[0 .. 2 + enc_len]) };
    unsafe { alloc.free(out); }
    return exact;
}

pub fn decodePacketV3(alloc: std.mem.Allocator, data: []const u8, is_binary: bool): !Packet {
    if (data.len == 0) return ERROR_PACKET;
    if (is_binary) {
        const pt = packetTypeFromV3Byte(data[0]) orelse return ERROR_PACKET;
        if (data.len == 1) {
            return .{ packetType: pt, data: .none, owned: false };
        }
        const dup = try unsafe { alloc.dupe(u8, data[1..]) };
        return .{ packetType: pt, data: .{ .binary = dup }, owned: true };
    }
    if (data[0] == 'b') {
        return try decodeBase64PacketV3(alloc, data[1..]);
    }
    const pt = packetTypeFromV3Char(data[0]) orelse return ERROR_PACKET;
    if (data.len == 1) {
        return .{ packetType: pt, data: .none, owned: false };
    }
    const dup = try unsafe { alloc.dupe(u8, data[1..]) };
    return .{ packetType: pt, data: .{ .text = dup }, owned: true };
}

pub fn decodeBase64PacketV3(alloc: std.mem.Allocator, msg: []const u8): !Packet {
    if (msg.len == 0) return ERROR_PACKET;
    const pt = packetTypeFromV3Char(msg[0]) orelse return ERROR_PACKET;
    const b64_part = msg[1..];
    if (b64_part.len == 0) {
        return .{ packetType: pt, data: .none, owned: false };
    }
    let buf = try unsafe { alloc.alloc(u8, (b64_part.len * 3) / 4 + 4) };
    errdefer { unsafe { alloc.free(buf); } }
    const dec_len = Base64.decode(buf, b64_part) catch {
        unsafe { alloc.free(buf); }
        return ERROR_PACKET;
    };
    const exact = try unsafe { alloc.dupe(u8, buf[0..dec_len]) };
    unsafe { alloc.free(buf); }
    return .{ packetType: pt, data: .{ .binary = exact }, owned: true };
}

/// Engine.IO v3 text payload format: `<len>:<packet><len>:<packet>...`
pub fn encodePayloadV3(alloc: std.mem.Allocator, packets: []const Packet, supportsBinary: bool): !V3Encoded {
    if (packets.len == 0) {
        return .{ .text = try unsafe { alloc.dupe(u8, "0:") } };
    }
    if (supportsBinary) {
        for (pkt of packets) {
            if (pkt.data == .binary) {
                return .{ .binary = try encodePayloadAsBinaryV3(alloc, packets) };
            }
        }
    }
    let out = OwnedBytes.init(alloc);
    for (pkt of packets) {
        let enc = try encodePacketV3(alloc, pkt, false);
        defer enc.deinit(alloc);
        const txt = switch (enc) {
            .text => |t| t,
            .binary => |b| b,
        };
        let len_buf: [24]u8 = undefined;
        const len_str = std.fmt.bufPrint(&len_buf, "{d}:", .{txt.len}) catch "0:";
        try out.appendSlice(len_str);
        try out.appendSlice(txt);
    }
    return .{ .text = try out.toOwnedSlice() };
}

/// Engine.IO v3 binary payload format:
/// [0x00 (string) | 0x01 (binary)] [digit bytes of length] [0xFF] [payload bytes]
pub fn encodePayloadAsBinaryV3(alloc: std.mem.Allocator, packets: []const Packet): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (pkt of packets) {
        let enc = try encodePacketV3(alloc, pkt, true);
        defer enc.deinit(alloc);
        let is_bin = false;
        let payload: []const u8 = "";
        switch (enc) {
            .text => |t| {
                is_bin = false;
                payload = t;
            },
            .binary => |b| {
                is_bin = true;
                payload = b;
            },
        }
        try out.appendByte(if (is_bin) 1 else 0);
        let len_buf: [24]u8 = undefined;
        const len_str = std.fmt.bufPrint(&len_buf, "{d}", .{payload.len}) catch "0";
        for (ch of len_str) {
            try out.appendByte(ch - '0');
        }
        try out.appendByte(255);
        try out.appendSlice(payload);
    }
    return try out.toOwnedSlice();
}

pub fn decodePayloadV3(alloc: std.mem.Allocator, data: []const u8): ![]Packet {
    let list: std.ArrayList(Packet) = .empty;
    errdefer {
        for (*p of list.items) p.deinit(alloc);
        list.deinit(alloc);
    }
    if (data.len == 0) return try list.toOwnedSlice(alloc);

    let i: usize = 0;
    while (i < data.len) {
        const colon = std.mem.indexOfScalarPos(u8, data, i, ':') orelse {
            try list.append(alloc, ERROR_PACKET);
            break;
        };
        const len_str = data[i..colon];
        const pkt_len = std.fmt.parseInt(usize, len_str, 10) catch {
            try list.append(alloc, ERROR_PACKET);
            break;
        };
        const start = colon + 1;
        if (start + pkt_len > data.len) {
            try list.append(alloc, ERROR_PACKET);
            break;
        }
        const slice = data[start .. start + pkt_len];
        if (slice.len > 0) {
            const pkt = try decodePacketV3(alloc, slice, false);
            try list.append(alloc, pkt);
        }
        i = start + pkt_len;
    }
    return try list.toOwnedSlice(alloc);
}

pub fn decodePayloadAsBinaryV3(alloc: std.mem.Allocator, data: []const u8): ![]Packet {
    let list: std.ArrayList(Packet) = .empty;
    errdefer {
        for (*p of list.items) p.deinit(alloc);
        list.deinit(alloc);
    }
    let i: usize = 0;
    while (i < data.len) {
        const is_bin = data[i] == 1;
        i += 1;
        let pkt_len: usize = 0;
        let found_sep = false;
        while (i < data.len) {
            if (data[i] == 255) {
                i += 1;
                found_sep = true;
                break;
            }
            if (data[i] > 9) {
                try list.append(alloc, ERROR_PACKET);
                return try list.toOwnedSlice(alloc);
            }
            pkt_len = pkt_len * 10 + usize(data[i]);
            i += 1;
        }
        if (!found_sep or i + pkt_len > data.len) {
            try list.append(alloc, ERROR_PACKET);
            break;
        }
        const slice = data[i .. i + pkt_len];
        const pkt = try decodePacketV3(alloc, slice, is_bin);
        try list.append(alloc, pkt);
        i += pkt_len;
    }
    return try list.toOwnedSlice(alloc);
}

pub fn ucs2Decode(alloc: std.mem.Allocator, input: []const u16): ![]u21 {
    let out: std.ArrayList(u21) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const value = input[i];
        i += 1;
        if (value >= 0xD800 and value <= 0xDBFF and i < input.len) {
            const extra = input[i];
            if ((extra & 0xFC00) == 0xDC00) {
                i += 1;
                const cp: u21 = (@as(u21, value & 0x3FF) << 10) + @as(u21, extra & 0x3FF) + 0x10000;
                try out.append(alloc, cp);
            } else {
                try out.append(alloc, @as(u21, value));
            }
        } else {
            try out.append(alloc, @as(u21, value));
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn utf8EncodeCodepoint(alloc: std.mem.Allocator, cp: u21, out: *std.ArrayList(u8)): !void {
    if (cp <= 0x7F) {
        try out.append(alloc, @truncate(cp));
    } else if (cp <= 0x7FF) {
        try out.append(alloc, @truncate(0xC0 | (cp >> 6)));
        try out.append(alloc, @truncate(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        try out.append(alloc, @truncate(0xE0 | (cp >> 12)));
        try out.append(alloc, @truncate(0x80 | ((cp >> 6) & 0x3F)));
        try out.append(alloc, @truncate(0x80 | (cp & 0x3F)));
    } else {
        try out.append(alloc, @truncate(0xF0 | (cp >> 18)));
        try out.append(alloc, @truncate(0x80 | ((cp >> 12) & 0x3F)));
        try out.append(alloc, @truncate(0x80 | ((cp >> 6) & 0x3F)));
        try out.append(alloc, @truncate(0x80 | (cp & 0x3F)));
    }
}
