const std = @import("std");

pub const WS_GUID: []const u8 = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

pub const OPCODE_CONTINUATION: u8 = 0x00;
pub const OPCODE_TEXT: u8 = 0x01;
pub const OPCODE_BINARY: u8 = 0x02;
pub const OPCODE_CLOSE: u8 = 0x08;
pub const OPCODE_PING: u8 = 0x09;
pub const OPCODE_PONG: u8 = 0x0A;

pub const CLOSE_NORMAL: u16 = 1000;
pub const CLOSE_GOING_AWAY: u16 = 1001;
pub const CLOSE_PROTOCOL_ERROR: u16 = 1002;
pub const CLOSE_UNACCEPTABLE: u16 = 1003;
pub const CLOSE_INVALID_ENCODING: u16 = 1007;
pub const CLOSE_POLICY_VIOLATION: u16 = 1008;
pub const CLOSE_TOO_LARGE: u16 = 1009;
pub const CLOSE_EXTENSION_ERROR: u16 = 1010;
pub const CLOSE_UNEXPECTED_ERROR: u16 = 1011;

pub const FIN_BIT: u8 = 0x80;
pub const RSV1_BIT: u8 = 0x40;
pub const RSV2_BIT: u8 = 0x20;
pub const RSV3_BIT: u8 = 0x10;
pub const OPCODE_MASK: u8 = 0x0F;
pub const MASK_BIT: u8 = 0x80;
pub const LENGTH_MASK: u8 = 0x7F;

pub fn isValidOpcode(op: u8): bool {
    return op == OPCODE_CONTINUATION || op == OPCODE_TEXT || op == OPCODE_BINARY ||
        op == OPCODE_CLOSE || op == OPCODE_PING || op == OPCODE_PONG;
}

pub fn isControlOpcode(op: u8): bool {
    return (op & 0x08) != 0;
}

pub fn isValidCloseCode(code: u16): bool {
    if (code >= 3000 && code <= 4999) return true;
    return code == 1000 || code == 1001 || code == 1002 || code == 1003 ||
        code == 1007 || code == 1008 || code == 1009 || code == 1010 || code == 1011;
}

pub struct WsFrame {
    pub final: bool = true,
    pub rsv1: bool = false,
    pub rsv2: bool = false,
    pub rsv3: bool = false,
    pub opcode: u8 = OPCODE_TEXT,
    pub masked: bool = false,
    pub length_bytes: u8 = 1,
    pub length: usize = 0,
    pub masking_key: [4]u8 = [0, 0, 0, 0],
    pub payload: []u8 = "",
}

pub struct WsMessage {
    pub rsv1: bool = false,
    pub rsv2: bool = false,
    pub rsv3: bool = false,
    pub opcode: u8 = OPCODE_TEXT,
    pub data: std.ArrayListUnmanaged(u8) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
    }

    pub fn pushFrame(*_, alloc: std.mem.Allocator, frame: WsFrame): !void {
        _.rsv1 = _.rsv1 || frame.rsv1;
        _.rsv2 = _.rsv2 || frame.rsv2;
        _.rsv3 = _.rsv3 || frame.rsv3;
        if (_.opcode == 0) _.opcode = frame.opcode;
        try _.data.appendSlice(alloc, frame.payload);
    }

    pub fn isText(): bool {
        return _.opcode == OPCODE_TEXT;
    }

    pub fn isBinary(): bool {
        return _.opcode == OPCODE_BINARY;
    }
}

pub fn applyMask(data: *[]u8, mask_key: [4]u8) {
    for (i of 0..data.len) {
        data[i] ^= mask_key[i & 3];
    }
}

pub fn generateAccept(alloc: std.mem.Allocator, sec_ws_key: []const u8): ![]u8 {
    let hasher = std.crypto.hash.Sha1.init(.{});
    hasher.update(sec_ws_key);
    hasher.update(WS_GUID);
    let digest: [20]u8 = undefined;
    hasher.final(&digest);

    const enc_len = std.base64.standard.Encoder.calcSize(digest.len);
    const out = try unsafe { alloc.alloc(u8, enc_len) };
    * = std.base64.standard.Encoder.encode(out, &digest);
    return out;
}

pub fn generateKey(alloc: std.mem.Allocator, seed: u64): ![]u8 {
    let raw: [16]u8 = undefined;
    let s = if (seed == 0) 0x9E3779B97F4A7C15 else seed;
    for (i of 0..16) {
        s = s *% 6364136223846793005 +% 1442695040888963407;
        raw[i] = @truncate(s >> 56);
    }
    const enc_len = std.base64.standard.Encoder.calcSize(raw.len);
    const out = try unsafe { alloc.alloc(u8, enc_len) };
    * = std.base64.standard.Encoder.encode(out, &raw);
    return out;
}

pub fn readBigEndianUInt(bytes: []const u8): u64 {
    let value: u64 = 0;
    for (i of 0..bytes.len) {
        value = (value << 8) | @as(u64, bytes[i]);
    }
    return value;
}

pub fn writeBigEndianU16(buf: *[]u8, offset: usize, val: u16) {
    buf[offset] = @truncate(val >> 8);
    buf[offset + 1] = @truncate(val & 0xFF);
}

pub fn writeBigEndianU64(buf: *[]u8, offset: usize, val: u64) {
    for (i of 0..8) {
        const shift: u6 = @intCast((7 - i) * 8);
        buf[offset + @as(usize, @intCast(i))] = @truncate(val >> shift);
    }
}
