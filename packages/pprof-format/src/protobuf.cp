// pprof-format protobuf wire-format encoder/decoder primitives (dist/esm/protobuf.js 1:1 port)
const std = @import("std");

pub const K_TYPE_VARINT: u3 = 0;
pub const K_TYPE_FIXED64: u3 = 1;
pub const K_TYPE_LENGTH_DELIM: u3 = 2;
pub const K_TYPE_FIXED32: u3 = 5;

pub err PbError {
    BufferTooSmall,
    UnexpectedEof,
    InvalidVarint,
    InvalidWireType,
    LengthMismatch,
}

/// Recorded submessage lengths for two-pass measure-then-encode (`EncodeContext`).
pub struct EncodeContext {
    pub alloc: std.mem.Allocator,
    pub lengths: std.ArrayListUnmanaged(usize),
    pub cursor: usize,

    pub static fn init(alloc: std.mem.Allocator): EncodeContext {
        return EncodeContext {
            alloc: alloc,
            lengths: std.ArrayListUnmanaged(usize).empty,
            cursor: 0,
        };
    }

    pub fn deinit(*_) {
        _.lengths.deinit(_.alloc);
    }

    pub fn pushLen(*_, len: usize): !void {
        try _.lengths.append(_.alloc, len);
    }

    pub fn nextLen(*_): !usize {
        if (_.cursor >= _.lengths.items.len) return error.LengthMismatch;
        const v = _.lengths.items[_.cursor];
        _.cursor += 1;
        return v;
    }

    pub fn resetCursor(*_) {
        _.cursor = 0;
    }
}

/// Byte length of an unsigned 64-bit varint (at least 1 byte, even for 0).
pub fn varintLengthU64(value_in: u64): usize {
    let v = value_in;
    let n: usize = 1;
    while (v >= 0x80) {
        v >>= 7;
        n += 1;
    }
    return n;
}

/// Byte length of a signed 64-bit varint (negative numbers use 10 bytes in protobuf).
pub fn varintLengthI64(value: i64): usize {
    if (value < 0) return 10;
    return varintLengthU64(@bitCast(value));
}

/// Byte length of a field tag `(field << 3) | wire_type`.
pub fn measureTag(field: u32): usize {
    return varintLengthU64(@as(u64, field) << 3);
}

/// Write a field tag into `buf[offset..]` and return the new offset.
pub fn encodeTag(buf: []u8, offset: usize, field: u32, wire_type: u3): usize {
    const tag: u64 = (@as(u64, field) << 3) | @as(u64, wire_type);
    return encodeVarintU64(buf, offset, tag);
}

/// Write an unsigned 64-bit varint into `buf[offset..]` and return the new offset.
pub fn encodeVarintU64(buf: []u8, offset: usize, value_in: u64): usize {
    let v = value_in;
    let pos = offset;
    while (v >= 0x80) {
        buf[pos] = @intCast((v & 0x7F) | 0x80);
        v >>= 7;
        pos += 1;
    }
    buf[pos] = @intCast(v);
    return pos + 1;
}

/// Write a signed 64-bit varint (two's complement 64-bit) into `buf[offset..]`.
pub fn encodeVarintI64(buf: []u8, offset: usize, value: i64): usize {
    const bits: u64 = @bitCast(value);
    return encodeVarintU64(buf, offset, bits);
}

pub struct DecodedVarint {
    pub value: u64,
    pub next_pos: usize,
}

/// Decode an unsigned 64-bit varint from `buf[start..end)`.
pub fn decodeVarintU64(buf: []const u8, start: usize, end: usize): !DecodedVarint {
    let result: u64 = 0;
    let shift: u6 = 0;
    let pos = start;
    while (pos < end) {
        const byte = buf[pos];
        pos += 1;
        result |= @as(u64, byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) {
            return DecodedVarint { value: result, next_pos: pos };
        }
        if (shift >= 63) {
            // Consume remaining continuation byte of 10-byte negative varint if present
            if (pos < end && (buf[pos] & 0x80) == 0) {
                return DecodedVarint { value: result, next_pos: pos + 1 };
            }
            return error.InvalidVarint;
        }
        shift += 7;
    }
    return error.UnexpectedEof;
}

/// Decode a signed 64-bit varint (`toSigned(decodeNumber(...))`).
pub fn decodeVarintI64(buf: []const u8, start: usize, end: usize): !i64 {
    const dv = try decodeVarintU64(buf, start, end);
    return @bitCast(dv.value);
}

/// Decode a packed repeated varint slice into `ArrayListUnmanaged(u64)`.
pub fn decodePackedU64(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize, out: *std.ArrayListUnmanaged(u64)): !void {
    let pos = start;
    while (pos < end) {
        const dv = try decodeVarintU64(buf, pos, end);
        try out.append(alloc, dv.value);
        pos = dv.next_pos;
    }
}

/// Decode a packed repeated signed varint slice into `ArrayListUnmanaged(i64)`.
pub fn decodePackedI64(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize, out: *std.ArrayListUnmanaged(i64)): !void {
    let pos = start;
    while (pos < end) {
        const dv = try decodeVarintU64(buf, pos, end);
        const signed: i64 = @bitCast(dv.value);
        try out.append(alloc, signed);
        pos = dv.next_pos;
    }
}

/// Encode little-endian 64-bit fixed integer into `buf[offset..]`.
pub fn encodeFixed64(buf: []u8, offset: usize, value: u64): usize {
    let v = value;
    for (i of 0..8) {
        buf[offset + @as(usize, @intCast(i))] = @intCast(v & 0xFF);
        v >>= 8;
    }
    return offset + 8;
}

/// Decode little-endian 64-bit fixed integer from `buf[start..]`.
pub fn decodeFixed64(buf: []const u8, start: usize, end: usize): !u64 {
    if (start + 8 > end) return error.UnexpectedEof;
    let out: u64 = 0;
    for (i of 0..8) {
        const sh: u6 = @intCast(i * 8);
        out |= @as(u64, buf[start + @as(usize, @intCast(i))]) << sh;
    }
    return out;
}

/// Decode packed fixed64 values into `ArrayListUnmanaged(u64)`.
pub fn decodePackedFixed64(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize, out: *std.ArrayListUnmanaged(u64)): !void {
    let pos = start;
    while (pos + 8 <= end) {
        const v = try decodeFixed64(buf, pos, end);
        try out.append(alloc, v);
        pos += 8;
    }
}

/// Encode IEEE 754 float64 as little-endian 8 bytes.
pub fn encodeDouble(buf: []u8, offset: usize, value: f64): usize {
    const bits: u64 = @bitCast(value);
    return encodeFixed64(buf, offset, bits);
}

/// Decode IEEE 754 float64 from little-endian 8 bytes.
pub fn decodeDouble(buf: []const u8, start: usize, end: usize): !f64 {
    const bits = try decodeFixed64(buf, start, end);
    return @bitCast(bits);
}

// ---------- Field-level measure & encode helpers ----------

pub fn measureU64Field(field: u32, value: u64, always: bool): usize {
    if (!always && value == 0) return 0;
    return measureTag(field) + varintLengthU64(value);
}

pub fn encodeU64Field(buf: []u8, offset: usize, field: u32, value: u64, always: bool): usize {
    if (!always && value == 0) return offset;
    const after_tag = encodeTag(buf, offset, field, K_TYPE_VARINT);
    return encodeVarintU64(buf, after_tag, value);
}

pub fn measureI64Field(field: u32, value: i64, always: bool): usize {
    if (!always && value == 0) return 0;
    return measureTag(field) + varintLengthI64(value);
}

pub fn encodeI64Field(buf: []u8, offset: usize, field: u32, value: i64, always: bool): usize {
    if (!always && value == 0) return offset;
    const after_tag = encodeTag(buf, offset, field, K_TYPE_VARINT);
    return encodeVarintI64(buf, after_tag, value);
}

pub fn measureBoolField(field: u32, value: bool, always: bool): usize {
    if (!always && !value) return 0;
    return measureTag(field) + 1;
}

pub fn encodeBoolField(buf: []u8, offset: usize, field: u32, value: bool, always: bool): usize {
    if (!always && !value) return offset;
    const after_tag = encodeTag(buf, offset, field, K_TYPE_VARINT);
    buf[after_tag] = if (value) 1 else 0;
    return after_tag + 1;
}

pub fn measureFixed64Field(field: u32, value: u64, always: bool): usize {
    if (!always && value == 0) return 0;
    return measureTag(field) + 8;
}

pub fn encodeFixed64Field(buf: []u8, offset: usize, field: u32, value: u64, always: bool): usize {
    if (!always && value == 0) return offset;
    const after_tag = encodeTag(buf, offset, field, K_TYPE_FIXED64);
    return encodeFixed64(buf, after_tag, value);
}

pub fn measureDoubleField(field: u32, value: f64, always: bool): usize {
    if (!always && value == 0.0) return 0;
    return measureTag(field) + 8;
}

pub fn encodeDoubleField(buf: []u8, offset: usize, field: u32, value: f64, always: bool): usize {
    if (!always && value == 0.0) return offset;
    const after_tag = encodeTag(buf, offset, field, K_TYPE_FIXED64);
    return encodeDouble(buf, after_tag, value);
}

pub fn measureBytesField(field: u32, bytes: []const u8, always: bool): usize {
    if (!always && bytes.len == 0) return 0;
    return measureTag(field) + varintLengthU64(@intCast(bytes.len)) + bytes.len;
}

pub fn encodeBytesField(buf: []u8, offset: usize, field: u32, bytes: []const u8, always: bool): usize {
    if (!always && bytes.len == 0) return offset;
    let pos = encodeTag(buf, offset, field, K_TYPE_LENGTH_DELIM);
    pos = encodeVarintU64(buf, pos, @intCast(bytes.len));
    @memcpy(buf[pos..(pos + bytes.len)], bytes);
    return pos + bytes.len;
}

pub fn measureStringField(field: u32, s: []const u8, always: bool): usize {
    return measureBytesField(field, s, always);
}

pub fn encodeStringField(buf: []u8, offset: usize, field: u32, s: []const u8, always: bool): usize {
    return encodeBytesField(buf, offset, field, s, always);
}

pub fn measurePackedU64Field(field: u32, values: []const u64, ctx: *EncodeContext): !usize {
    if (values.len == 0) return 0;
    let payload_len: usize = 0;
    for (v of values) payload_len += varintLengthU64(v);
    try ctx.pushLen(payload_len);
    return measureTag(field) + varintLengthU64(@intCast(payload_len)) + payload_len;
}

pub fn encodePackedU64Field(buf: []u8, offset: usize, field: u32, values: []const u64, ctx: *EncodeContext): !usize {
    if (values.len == 0) return offset;
    const payload_len = try ctx.nextLen();
    let pos = encodeTag(buf, offset, field, K_TYPE_LENGTH_DELIM);
    pos = encodeVarintU64(buf, pos, @intCast(payload_len));
    for (v of values) {
        pos = encodeVarintU64(buf, pos, v);
    }
    return pos;
}

pub fn measurePackedI64Field(field: u32, values: []const i64, ctx: *EncodeContext): !usize {
    if (values.len == 0) return 0;
    let payload_len: usize = 0;
    for (v of values) payload_len += varintLengthI64(v);
    try ctx.pushLen(payload_len);
    return measureTag(field) + varintLengthU64(@intCast(payload_len)) + payload_len;
}

pub fn encodePackedI64Field(buf: []u8, offset: usize, field: u32, values: []const i64, ctx: *EncodeContext): !usize {
    if (values.len == 0) return offset;
    const payload_len = try ctx.nextLen();
    let pos = encodeTag(buf, offset, field, K_TYPE_LENGTH_DELIM);
    pos = encodeVarintU64(buf, pos, @intCast(payload_len));
    for (v of values) {
        pos = encodeVarintI64(buf, pos, v);
    }
    return pos;
}

pub fn measurePackedFixed64Field(field: u32, values: []const u64): usize {
    if (values.len == 0) return 0;
    const payload_len = values.len * 8;
    return measureTag(field) + varintLengthU64(@intCast(payload_len)) + payload_len;
}

pub fn encodePackedFixed64Field(buf: []u8, offset: usize, field: u32, values: []const u64): usize {
    if (values.len == 0) return offset;
    const payload_len = values.len * 8;
    let pos = encodeTag(buf, offset, field, K_TYPE_LENGTH_DELIM);
    pos = encodeVarintU64(buf, pos, @intCast(payload_len));
    for (v of values) {
        pos = encodeFixed64(buf, pos, v);
    }
    return pos;
}

pub fn measureSubmessage(field: u32, sub_len: usize, ctx: *EncodeContext): !usize {
    try ctx.pushLen(sub_len);
    return measureTag(field) + varintLengthU64(@intCast(sub_len)) + sub_len;
}

pub fn encodeSubmessageHeader(buf: []u8, offset: usize, field: u32, ctx: *EncodeContext): !usize {
    const sub_len = try ctx.nextLen();
    const pos = encodeTag(buf, offset, field, K_TYPE_LENGTH_DELIM);
    return encodeVarintU64(buf, pos, @intCast(sub_len));
}

pub fn verifyEncodedLength(end: usize, expected: usize): !void {
    if (end != expected) return error.LengthMismatch;
}

// ---------- Wire field scanner (`decodeFields`) ----------

pub struct FieldSpan {
    pub field: u32,
    pub wire_type: u3,
    pub start: usize,
    pub end: usize,
}

pub struct FieldReader {
    pub buf: []const u8,
    pub pos: usize,
    pub end: usize,

    pub static fn init(buf: []const u8, start: usize, end: usize): FieldReader {
        return FieldReader {
            buf: buf,
            pos: start,
            end: @min(end, buf.len),
        };
    }

    pub fn next(*_): !FieldSpan? {
        if (_.pos >= _.end) return null;
        const tag_dec = try decodeVarintU64(_.buf, _.pos, _.end);
        _.pos = tag_dec.next_pos;
        const wire_type: u3 = @intCast(tag_dec.value & 0x07);
        const field: u32 = @intCast(tag_dec.value >> 3);

        if (wire_type == K_TYPE_VARINT) {
            const val_start = _.pos;
            const val_dec = try decodeVarintU64(_.buf, _.pos, _.end);
            _.pos = val_dec.next_pos;
            return FieldSpan { field: field, wire_type: wire_type, start: val_start, end: _.pos };
        } else if (wire_type == K_TYPE_FIXED64) {
            const val_start = _.pos;
            if (_.pos + 8 > _.end) return error.UnexpectedEof;
            _.pos += 8;
            return FieldSpan { field: field, wire_type: wire_type, start: val_start, end: _.pos };
        } else if (wire_type == K_TYPE_LENGTH_DELIM) {
            const len_dec = try decodeVarintU64(_.buf, _.pos, _.end);
            const len: usize = @intCast(len_dec.value);
            const val_start = len_dec.next_pos;
            const val_end = @min(val_start + len, _.end);
            _.pos = val_end;
            return FieldSpan { field: field, wire_type: wire_type, start: val_start, end: val_end };
        } else if (wire_type == K_TYPE_FIXED32) {
            const val_start = _.pos;
            if (_.pos + 4 > _.end) return error.UnexpectedEof;
            _.pos += 4;
            return FieldSpan { field: field, wire_type: wire_type, start: val_start, end: _.pos };
        }
        return error.InvalidWireType;
    }
}
