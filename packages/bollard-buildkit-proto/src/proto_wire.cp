// Protobuf wire format encoder/decoder and gRPC framing primitives
// Supports varint, zigzag, fixed32/64, length-delimited bytes/strings, and gRPC 5-byte frames.

const std = @import("std");

pub const BUILDKIT_PROTO_VERSION: []const u8 = "0.10.0";

pub enum WireType {
    Varint,
    Fixed64,
    LengthDelimited,
    StartGroup,
    EndGroup,
    Fixed32,

    pub fn code(): u3 {
        switch (_) {
            WireType.Varint => return 0,
            WireType.Fixed64 => return 1,
            WireType.LengthDelimited => return 2,
            WireType.StartGroup => return 3,
            WireType.EndGroup => return 4,
            WireType.Fixed32 => return 5,
        }
    }

    pub static fn fromCode(c: u3): WireType? {
        switch (c) {
            0 => return WireType.Varint,
            1 => return WireType.Fixed64,
            2 => return WireType.LengthDelimited,
            3 => return WireType.StartGroup,
            4 => return WireType.EndGroup,
            5 => return WireType.Fixed32,
            else => return null,
        }
    }
}

pub struct ProtoKeyValue {
    pub key: []const u8;
    pub value: []const u8;

    pub static fn init(k: []const u8, v: []const u8): ProtoKeyValue {
        return ProtoKeyValue{ .key = k, .value = v };
    }
}

pub struct ProtoTag {
    pub field_number: u32;
    pub wire_type: WireType;
}

pub struct GrpcMethodDescriptor {
    pub service: []const u8;
    pub method: []const u8;
    pub path: []const u8;
    pub request_type: []const u8;
    pub response_type: []const u8;
    pub client_streaming: bool;
    pub server_streaming: bool;
}

pub struct ProtoWriter {
    pub buf: std.ArrayList(u8);

    pub static fn init(): ProtoWriter {
        return ProtoWriter{
            .buf = std.ArrayList(u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn writeVarint(*_, alloc: std.mem.Allocator, value: u64): !void {
        let v = value;
        while (v >= 0x80) {
            const byte: u8 = @intCast((v & 0x7F) | 0x80);
            try _.buf.append(alloc, byte);
            v >>= 7;
        }
        try _.buf.append(alloc, @intCast(v & 0x7F));
    }

    pub fn writeTag(*_, alloc: std.mem.Allocator, field_number: u32, wt: WireType): !void {
        const tag: u64 = (@as(u64, field_number) << 3) | @as(u64, wt.code());
        try _.writeVarint(alloc, tag);
    }

    pub fn writeInt64Field(*_, alloc: std.mem.Allocator, field_number: u32, val: i64): !void {
        if (val == 0) return;
        try _.writeTag(alloc, field_number, WireType.Varint);
        try _.writeVarint(alloc, @bitCast(val));
    }

    pub fn writeInt32Field(*_, alloc: std.mem.Allocator, field_number: u32, val: i32): !void {
        if (val == 0) return;
        try _.writeTag(alloc, field_number, WireType.Varint);
        const wide: i64 = @intCast(val);
        try _.writeVarint(alloc, @bitCast(wide));
    }

    pub fn writeUint64Field(*_, alloc: std.mem.Allocator, field_number: u32, val: u64): !void {
        if (val == 0) return;
        try _.writeTag(alloc, field_number, WireType.Varint);
        try _.writeVarint(alloc, val);
    }

    pub fn writeBoolField(*_, alloc: std.mem.Allocator, field_number: u32, val: bool): !void {
        if (!val) return;
        try _.writeTag(alloc, field_number, WireType.Varint);
        try _.buf.append(alloc, 1);
    }

    pub fn writeBytesField(*_, alloc: std.mem.Allocator, field_number: u32, data: []const u8): !void {
        if (data.len == 0) return;
        try _.writeTag(alloc, field_number, WireType.LengthDelimited);
        try _.writeVarint(alloc, @intCast(data.len));
        try _.buf.appendSlice(alloc, data);
    }

    pub fn writeStringField(*_, alloc: std.mem.Allocator, field_number: u32, text: []const u8): !void {
        try _.writeBytesField(alloc, field_number, text);
    }

    pub fn writeFixed32Field(*_, alloc: std.mem.Allocator, field_number: u32, val: u32): !void {
        if (val == 0) return;
        try _.writeTag(alloc, field_number, WireType.Fixed32);
        let bytes: [4]u8 = std.mem.zeroes([4]u8);
        std.mem.writeInt(u32, &bytes, val, .little);
        try _.buf.appendSlice(alloc, &bytes);
    }

    pub fn writeFixed64Field(*_, alloc: std.mem.Allocator, field_number: u32, val: u64): !void {
        if (val == 0) return;
        try _.writeTag(alloc, field_number, WireType.Fixed64);
        let bytes: [8]u8 = std.mem.zeroes([8]u8);
        std.mem.writeInt(u64, &bytes, val, .little);
        try _.buf.appendSlice(alloc, &bytes);
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ![]u8 {
        return try _.buf.toOwnedSlice(alloc);
    }
}

pub struct ProtoReader {
    pub data: []const u8;
    pub pos: usize;

    pub static fn init(data: []const u8): ProtoReader {
        return ProtoReader{ .data = data, .pos = 0 };
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    pub fn readVarint(*_): !u64 {
        let result: u64 = 0;
        let shift: u6 = 0;
        while (_.pos < _.data.len) {
            const b = _.data[_.pos];
            _.pos += 1;
            result |= @as(u64, b & 0x7F) << shift;
            if ((b & 0x80) == 0) {
                return result;
            }
            if (shift >= 63) {
                return error.VarintOverflow;
            }
            shift += 7;
        }
        return error.UnexpectedEof;
    }

    pub fn readTag(*_): !ProtoTag {
        const raw = try _.readVarint();
        const wt_code: u3 = @intCast(raw & 0x07);
        const wt = WireType.fromCode(wt_code) orelse return error.InvalidWireType;
        return ProtoTag{
            .field_number = @intCast(raw >> 3),
            .wire_type = wt,
        };
    }

    pub fn readBytes(*_): ![]const u8 {
        const n_u64 = try _.readVarint();
        const n: usize = @intCast(n_u64);
        if (_.pos + n > _.data.len) {
            return error.UnexpectedEof;
        }
        const slice = _.data[_.pos .. _.pos + n];
        _.pos += n;
        return slice;
    }

    pub fn readFixed32(*_): !u32 {
        if (_.pos + 4 > _.data.len) {
            return error.UnexpectedEof;
        }
        const val = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return val;
    }

    pub fn readFixed64(*_): !u64 {
        if (_.pos + 8 > _.data.len) {
            return error.UnexpectedEof;
        }
        const val = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return val;
    }

    pub fn skipField(*_, wt: WireType): !void {
        switch (wt) {
            WireType.Varint => {
                * = try _.readVarint();
            },
            WireType.Fixed64 => {
                * = try _.readFixed64();
            },
            WireType.LengthDelimited => {
                * = try _.readBytes();
            },
            WireType.Fixed32 => {
                * = try _.readFixed32();
            },
            else => return error.UnsupportedWireType,
        }
    }
}

pub struct GrpcFrame {
    pub compressed: bool;
    pub payload: []const u8;

    pub static fn encodeAlloc(alloc: std.mem.Allocator, compressed: bool, payload: []const u8): ![]u8 {
        let out = try unsafe { alloc.alloc(u8, 5 + payload.len) };
        out[0] = if (compressed) 1 else 0;
        std.mem.writeInt(u32, out[1..5], @intCast(payload.len), .big);
        @memcpy(out[5..], payload);
        return out;
    }

    pub static fn decode(raw: []const u8): !GrpcFrame {
        if (raw.len < 5) {
            return error.TruncatedGrpcFrame;
        }
        const comp = raw[0] != 0;
        const payload_len: usize = @intCast(std.mem.readInt(u32, raw[1..5], .big));
        if (raw.len < 5 + payload_len) {
            return error.TruncatedGrpcFrame;
        }
        return GrpcFrame{
            .compressed = comp,
            .payload = raw[5 .. 5 + payload_len],
        };
    }
}

pub fn zigzagEncode64(v: i64): u64 {
    const shifted: u64 = @bitCast(v << 1);
    const sign: u64 = @bitCast(v >> 63);
    return shifted ^ sign;
}

pub fn zigzagDecode64(v: u64): i64 {
    const half: i64 = @bitCast(v >> 1);
    const mask: i64 = -@as(i64, @intCast(v & 1));
    return half ^ mask;
}
