// Protobuf 3 wire format primitives, Timestamp, and Duration for console-api.

const std = @import("std");

pub error WireErr {
    UnexpectedEof,
    VarintOverflow,
    InvalidWireType,
    InvalidEnumValue,
    OutOfMemory,
}

pub enum WireType: u8 {
    Varint = 0,
    Fixed64 = 1,
    LengthDelimited = 2,
    StartGroup = 3,
    EndGroup = 4,
    Fixed32 = 5,
}

pub struct WireTag {
    field_number: u32,
    wire_type: WireType,
}

pub struct Timestamp {
    seconds: i64 = 0,
    nanos: i32 = 0,

    pub static fn zero(): Timestamp {
        return Timestamp{ seconds: 0, nanos: 0 };
    }

    pub static fn fromNanos(total_nanos: i128): Timestamp {
        const secs: i64 = @intCast(@divFloor(total_nanos, 1_000_000_000));
        const rem: i32 = @intCast(@mod(total_nanos, 1_000_000_000));
        return Timestamp{ seconds: secs, nanos: rem };
    }

    pub static fn fromMillis(total_ms: i64): Timestamp {
        const secs = @divFloor(total_ms, 1000);
        const rem_ms = @mod(total_ms, 1000);
        return Timestamp{ seconds: secs, nanos: @intCast(rem_ms * 1_000_000) };
    }

    pub fn toNanos(): i128 {
        return @as(i128, _.seconds) * 1_000_000_000 + @as(i128, _.nanos);
    }

    pub fn eql(other: Timestamp): bool {
        return _.seconds == other.seconds && _.nanos == other.nanos;
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.seconds != 0) {
            writeTag(buf, alloc, 1, .Varint)?;
            writeVarint(buf, alloc, @bitCast(_.seconds))?;
        }
        if (_.nanos != 0) {
            writeTag(buf, alloc, 2, .Varint)?;
            writeVarint(buf, alloc, @bitCast(@as(i64, _.nanos)))?;
        }
    }

    pub static fn decode(data: []const u8): Timestamp! {
        let out = Timestamp{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.seconds = @bitCast(reader.readVarint()?); },
                2 => { out.nanos = @truncate(@as(i64, @bitCast(reader.readVarint()?))); },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct Duration {
    seconds: i64 = 0,
    nanos: i32 = 0,

    pub static fn zero(): Duration {
        return Duration{ seconds: 0, nanos: 0 };
    }

    pub static fn fromNanos(total_nanos: u64): Duration {
        return Duration{
            seconds: @intCast(total_nanos / 1_000_000_000),
            nanos: @intCast(total_nanos % 1_000_000_000),
        };
    }

    pub static fn fromMillis(total_ms: u64): Duration {
        return Duration{
            seconds: @intCast(total_ms / 1000),
            nanos: @intCast((total_ms % 1000) * 1_000_000),
        };
    }

    pub fn toNanos(): i128 {
        return @as(i128, _.seconds) * 1_000_000_000 + @as(i128, _.nanos);
    }

    pub fn eql(other: Duration): bool {
        return _.seconds == other.seconds && _.nanos == other.nanos;
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.seconds != 0) {
            writeTag(buf, alloc, 1, .Varint)?;
            writeVarint(buf, alloc, @bitCast(_.seconds))?;
        }
        if (_.nanos != 0) {
            writeTag(buf, alloc, 2, .Varint)?;
            writeVarint(buf, alloc, @bitCast(@as(i64, _.nanos)))?;
        }
    }

    pub static fn decode(data: []const u8): Duration! {
        let out = Duration{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.seconds = @bitCast(reader.readVarint()?); },
                2 => { out.nanos = @truncate(@as(i64, @bitCast(reader.readVarint()?))); },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub fn zigzagEncode64(v: i64): u64 {
    const shifted: u64 = @bitCast(v << 1);
    const sign: u64 = @bitCast(v >> 63);
    return shifted ^ sign;
}

pub fn zigzagDecode64(v: u64): i64 {
    const half: i64 = @bitCast(v >> 1);
    const neg: i64 = @bitCast(0 -% (v & 1));
    return half ^ neg;
}

pub fn writeVarint(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u64): !void {
    let v = value;
    while (v >= 0x80) {
        const byte: u8 = @intCast((v & 0x7f) | 0x80);
        buf.append(alloc, byte)?;
        v >>= 7;
    }
    buf.append(alloc, @intCast(v))?;
}

pub fn writeTag(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, wire_type: WireType): !void {
    const key: u64 = (@as(u64, field_number) << 3) | @as(u64, @intFromEnum(wire_type));
    writeVarint(buf, alloc, key)?;
}

pub fn writeBytesField(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, bytes: []const u8): !void {
    writeTag(buf, alloc, field_number, .LengthDelimited)?;
    writeVarint(buf, alloc, bytes.len)?;
    buf.appendSlice(alloc, bytes)?;
}

pub fn writeStringField(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, s: []const u8): !void {
    writeBytesField(buf, alloc, field_number, s)?;
}

pub fn writeU64Field(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: u64): !void {
    writeTag(buf, alloc, field_number, .Varint)?;
    writeVarint(buf, alloc, v)?;
}

pub fn writeU32Field(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: u32): !void {
    writeTag(buf, alloc, field_number, .Varint)?;
    writeVarint(buf, alloc, v)?;
}

pub fn writeI32Field(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: i32): !void {
    writeTag(buf, alloc, field_number, .Varint)?;
    writeVarint(buf, alloc, @bitCast(@as(i64, v)))?;
}

pub fn writeSint64Field(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: i64): !void {
    writeTag(buf, alloc, field_number, .Varint)?;
    writeVarint(buf, alloc, zigzagEncode64(v))?;
}

pub fn writeBoolField(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: bool): !void {
    writeTag(buf, alloc, field_number, .Varint)?;
    writeVarint(buf, alloc, if (v) 1 else 0)?;
}

pub fn writeSubMsg(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, msg: anytype): !void {
    let sub: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer sub.deinit(alloc);
    msg.encode(&sub, alloc)?;
    writeBytesField(buf, alloc, field_number, sub.items)?;
}

pub struct WireReader {
    data: []const u8,
    pos: usize = 0,

    pub static fn init(data: []const u8): WireReader {
        return WireReader{ data: data, pos: 0 };
    }

    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    pub fn readVarint(*_): u64! {
        let result: u64 = 0;
        let shift: u6 = 0;
        while (true) {
            if (_.pos >= _.data.len) return WireErr.UnexpectedEof;
            const b = _.data[_.pos];
            _.pos += 1;
            result |= @as(u64, b & 0x7f) << shift;
            if ((b & 0x80) == 0) return result;
            if (shift >= 63) return WireErr.VarintOverflow;
            shift += 7;
        }
    }

    pub fn readTag(*_): WireTag! {
        const key = _.readVarint()?;
        const wt_raw: u8 = @intCast(key & 0x07);
        const wt: WireType = switch (wt_raw) {
            0 => .Varint,
            1 => .Fixed64,
            2 => .LengthDelimited,
            3 => .StartGroup,
            4 => .EndGroup,
            5 => .Fixed32,
            else => return WireErr.InvalidWireType,
        };
        return WireTag{ field_number: @intCast(key >> 3), wire_type: wt };
    }

    pub fn readBytes(*_): ([]const u8)! {
        const len: usize = @intCast(_.readVarint()?);
        if (_.pos + len > _.data.len) return WireErr.UnexpectedEof;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }

    pub fn readBool(*_): bool! {
        return (_.readVarint()?) != 0;
    }

    pub fn readU32(*_): u32! {
        return @truncate(_.readVarint()?);
    }

    pub fn readI32(*_): i32! {
        return @truncate(@as(i64, @bitCast(_.readVarint()?)));
    }

    pub fn readSint64(*_): i64! {
        return zigzagDecode64(_.readVarint()?);
    }

    pub fn skipField(*_, wire_type: WireType): !void {
        switch (wire_type) {
            .Varint => { * = _.readVarint()?; },
            .Fixed64 => {
                if (_.pos + 8 > _.data.len) return WireErr.UnexpectedEof;
                _.pos += 8;
            },
            .LengthDelimited => { * = _.readBytes()?; },
            .Fixed32 => {
                if (_.pos + 4 > _.data.len) return WireErr.UnexpectedEof;
                _.pos += 4;
            },
            else => return WireErr.InvalidWireType,
        }
    }
}

pub fn dupeStr(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    return unsafe { alloc.dupe(u8, s) };
}
