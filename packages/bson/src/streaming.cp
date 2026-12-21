// Streaming BSON 1.1 binary writer (single-pass with header patching),
// streaming BSON multi-document reader, and MongoDB OP_MSG wire-protocol framing.
const std = @import("std");
import { BSONError } from "./error.cp";
import {
    MIN_BSON_DOCUMENT_SIZE,
    MAX_BSON_SIZE,
    BSON_DATA_NUMBER,
    BSON_DATA_STRING,
    BSON_DATA_OBJECT,
    BSON_DATA_ARRAY,
    BSON_DATA_BINARY,
    BSON_DATA_UNDEFINED,
    BSON_DATA_OID,
    BSON_DATA_BOOLEAN,
    BSON_DATA_DATE,
    BSON_DATA_NULL,
    BSON_DATA_REGEXP,
    BSON_DATA_CODE,
    BSON_DATA_SYMBOL,
    BSON_DATA_INT,
    BSON_DATA_TIMESTAMP,
    BSON_DATA_LONG,
    BSON_DATA_DECIMAL128,
    BSON_DATA_MIN_KEY,
    BSON_DATA_MAX_KEY,
    BSON_BINARY_SUBTYPE_BYTE_ARRAY,
} from "./constants.cp";
import { getInt32LE, setInt32LE, validateKey } from "./byte_utils.cp";
import { ObjectId } from "./objectid.cp";
import { Long } from "./long.cp";
import { Decimal128 } from "./decimal128.cp";
import { Binary } from "./binary.cp";
import { Timestamp, BSONRegExp } from "./types.cp";
import { DeserializeOptions, ParsedBSON, deserialize } from "./deserializer.cp";

/// Single-pass streaming BSON binary encoder that writes elements directly into a growable
/// byte buffer and patches 4-byte little-endian document size headers upon closing.
pub struct BSONStreamWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8) = .empty,
    /// Stack of open document/array header byte offsets waiting to be patched.
    frames: std.ArrayListUnmanaged(usize) = .empty,
    check_keys: bool = false,

    pub static fn init(alloc: std.mem.Allocator, check_keys: bool): !BSONStreamWriter {
        let w = BSONStreamWriter { alloc: alloc, check_keys: check_keys };
        try w.pushFrame();
        return w;
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
        _.frames.deinit(_.alloc);
    }

    fn pushFrame(*_): !void {
        const start = _.buf.items.len;
        try _.frames.append(_.alloc, start);
        const zero4: [4]u8 = [0, 0, 0, 0];
        try _.buf.appendSlice(_.alloc, &zero4);
    }

    fn writeKey(*_, type_byte: u8, key: []const u8): !void {
        try validateKey(key, _.check_keys);
        try _.buf.append(_.alloc, type_byte);
        try _.buf.appendSlice(_.alloc, key);
        try _.buf.append(_.alloc, 0);
    }

    fn writeI32Raw(*_, v: i32): !void {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(i32, &tmp, v, .little);
        try _.buf.appendSlice(_.alloc, &tmp);
    }

    fn writeI64Raw(*_, v: i64): !void {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(i64, &tmp, v, .little);
        try _.buf.appendSlice(_.alloc, &tmp);
    }

    fn writeU64Raw(*_, v: u64): !void {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        try _.buf.appendSlice(_.alloc, &tmp);
    }

    pub fn writeDouble(*_, key: []const u8, val: f64): !void {
        try _.writeKey(BSON_DATA_NUMBER, key);
        const bits: u64 = @bitCast(val);
        try _.writeU64Raw(bits);
    }

    pub fn writeString(*_, key: []const u8, val: []const u8): !void {
        try _.writeKey(BSON_DATA_STRING, key);
        try _.writeI32Raw(@intCast(val.len + 1));
        try _.buf.appendSlice(_.alloc, val);
        try _.buf.append(_.alloc, 0);
    }

    pub fn writeInt32(*_, key: []const u8, val: i32): !void {
        try _.writeKey(BSON_DATA_INT, key);
        try _.writeI32Raw(val);
    }

    pub fn writeInt64(*_, key: []const u8, val: i64): !void {
        try _.writeKey(BSON_DATA_LONG, key);
        try _.writeI64Raw(val);
    }

    pub fn writeLong(*_, key: []const u8, val: Long): !void {
        try _.writeKey(BSON_DATA_LONG, key);
        const raw = val.toBytesLE();
        try _.buf.appendSlice(_.alloc, &raw);
    }

    pub fn writeBool(*_, key: []const u8, val: bool): !void {
        try _.writeKey(BSON_DATA_BOOLEAN, key);
        try _.buf.append(_.alloc, if (val) 1 else 0);
    }

    pub fn writeNull(*_, key: []const u8): !void {
        try _.writeKey(BSON_DATA_NULL, key);
    }

    pub fn writeUndefined(*_, key: []const u8): !void {
        try _.writeKey(BSON_DATA_UNDEFINED, key);
    }

    pub fn writeObjectId(*_, key: []const u8, oid: ObjectId): !void {
        try _.writeKey(BSON_DATA_OID, key);
        try _.buf.appendSlice(_.alloc, &oid.id);
    }

    pub fn writeDateTime(*_, key: []const u8, epoch_ms: i64): !void {
        try _.writeKey(BSON_DATA_DATE, key);
        try _.writeI64Raw(epoch_ms);
    }

    pub fn writeTimestamp(*_, key: []const u8, ts: Timestamp): !void {
        try _.writeKey(BSON_DATA_TIMESTAMP, key);
        try _.writeU64Raw(ts.toU64());
    }

    pub fn writeDecimal128(*_, key: []const u8, d: Decimal128): !void {
        try _.writeKey(BSON_DATA_DECIMAL128, key);
        try _.buf.appendSlice(_.alloc, &d.bytes);
    }

    pub fn writeBinary(*_, key: []const u8, bin: Binary): !void {
        try _.writeKey(BSON_DATA_BINARY, key);
        const payload = bin.value();
        if (bin.sub_type == BSON_BINARY_SUBTYPE_BYTE_ARRAY) {
            try _.writeI32Raw(@intCast(payload.len + 4));
            try _.buf.append(_.alloc, bin.sub_type);
            try _.writeI32Raw(@intCast(payload.len));
        } else {
            try _.writeI32Raw(@intCast(payload.len));
            try _.buf.append(_.alloc, bin.sub_type);
        }
        try _.buf.appendSlice(_.alloc, payload);
    }

    pub fn writeRegExp(*_, key: []const u8, re: BSONRegExp): !void {
        try _.writeKey(BSON_DATA_REGEXP, key);
        try _.buf.appendSlice(_.alloc, re.pattern);
        try _.buf.append(_.alloc, 0);
        try _.buf.appendSlice(_.alloc, re.options);
        try _.buf.append(_.alloc, 0);
    }

    pub fn writeCode(*_, key: []const u8, code: []const u8): !void {
        try _.writeKey(BSON_DATA_CODE, key);
        try _.writeI32Raw(@intCast(code.len + 1));
        try _.buf.appendSlice(_.alloc, code);
        try _.buf.append(_.alloc, 0);
    }

    pub fn writeSymbol(*_, key: []const u8, sym: []const u8): !void {
        try _.writeKey(BSON_DATA_SYMBOL, key);
        try _.writeI32Raw(@intCast(sym.len + 1));
        try _.buf.appendSlice(_.alloc, sym);
        try _.buf.append(_.alloc, 0);
    }

    pub fn writeMinKey(*_, key: []const u8): !void {
        try _.writeKey(BSON_DATA_MIN_KEY, key);
    }

    pub fn writeMaxKey(*_, key: []const u8): !void {
        try _.writeKey(BSON_DATA_MAX_KEY, key);
    }

    pub fn beginDocument(*_, key: []const u8): !void {
        try _.writeKey(BSON_DATA_OBJECT, key);
        try _.pushFrame();
    }

    pub fn beginArray(*_, key: []const u8): !void {
        try _.writeKey(BSON_DATA_ARRAY, key);
        try _.pushFrame();
    }

    pub fn endContainer(*_): !void {
        if (_.frames.items.len <= 1) return BSONError.InvalidDocumentSize;
        const start = _.frames.pop().?;
        try _.buf.append(_.alloc, 0);
        const total = _.buf.items.len - start;
        if (total > MAX_BSON_SIZE) return BSONError.SizeExceeded;
        try setInt32LE(_.buf.items, start, @intCast(total));
    }

    /// Finalize the root document, patch its 4-byte size header, and return an owned BSON buffer.
    pub fn finish(*_): ![]u8 {
        if (_.frames.items.len != 1) return BSONError.InvalidDocumentSize;
        const start = _.frames.pop().?;
        try _.buf.append(_.alloc, 0);
        const total = _.buf.items.len - start;
        if (total > MAX_BSON_SIZE) return BSONError.SizeExceeded;
        try setInt32LE(_.buf.items, start, @intCast(total));
        return try _.buf.toOwnedSlice(_.alloc);
    }
}

/// Streaming reader iterating concatenated BSON documents from a contiguous byte buffer.
pub struct BSONStreamReader {
    buf: []const u8,
    offset: usize = 0,

    pub static fn init(buf: []const u8): BSONStreamReader {
        return BSONStreamReader { buf: buf, offset: 0 };
    }

    pub fn hasNext(): bool {
        return _.offset < _.buf.len;
    }

    pub fn bytesRemaining(): usize {
        return if (_.offset <= _.buf.len) _.buf.len - _.offset else 0;
    }

    /// Yield the raw byte slice of the next BSON document without deserializing it.
    pub fn nextRawDocument(*_): !([]const u8)? {
        if (_.offset >= _.buf.len) return null;
        if (_.offset + MIN_BSON_DOCUMENT_SIZE > _.buf.len) return BSONError.BufferTooShort;
        const raw_len = try getInt32LE(_.buf, _.offset);
        if (raw_len < MIN_BSON_DOCUMENT_SIZE) return BSONError.InvalidDocumentSize;
        const ulen: usize = @intCast(raw_len);
        if (_.offset + ulen > _.buf.len) return BSONError.BufferTooShort;
        if (_.buf[_.offset + ulen - 1] != 0) return BSONError.MissingNullTerminator;
        const slice = _.buf[_.offset..(_.offset + ulen)];
        _.offset += ulen;
        return slice;
    }

    /// Yield and deserialize the next BSON document.
    pub fn nextDocument(*_, alloc: std.mem.Allocator, opts: DeserializeOptions): !ParsedBSON? {
        const raw = (try _.nextRawDocument()) orelse return null;
        return try deserialize(alloc, raw, opts);
    }
}

// ============================================================================
// MongoDB Wire Protocol OP_MSG (opcode 2013) Framing Helpers
// ============================================================================

pub const OP_MSG_OPCODE: i32 = 2013;

pub struct OpMsgFrame {
    pub request_id: i32,
    pub response_to: i32,
    pub flags: u32,
    pub body_bson: []const u8,
}

/// Encode a MongoDB OP_MSG wire-protocol packet containing a single Section-0 BSON body.
pub fn encodeOpMsg(alloc: std.mem.Allocator, request_id: i32, response_to: i32, flags: u32, body_bson: []const u8): ![]u8 {
    // 16-byte MsgHeader + 4-byte flagBits + 1-byte section kind (0) + body_bson
    const total_len: usize = 16 + 4 + 1 + body_bson.len;
    let out = try unsafe { alloc.alloc(u8, total_len) };
    std.mem.writeInt(i32, out[0..4], @intCast(total_len), .little);
    std.mem.writeInt(i32, out[4..8], request_id, .little);
    std.mem.writeInt(i32, out[8..12], response_to, .little);
    std.mem.writeInt(i32, out[12..16], OP_MSG_OPCODE, .little);
    std.mem.writeInt(u32, out[16..20], flags, .little);
    out[20] = 0; // Section kind 0 = Body
    @memcpy(out[21..], body_bson);
    return out;
}

/// Decode a MongoDB OP_MSG wire-protocol packet into an `OpMsgFrame` (zero-copy body slice).
pub fn decodeOpMsg(packet: []const u8): !OpMsgFrame {
    if (packet.len < 21 + MIN_BSON_DOCUMENT_SIZE) return BSONError.BufferTooShort;
    const msg_len = std.mem.readInt(i32, packet[0..4], .little);
    if (msg_len < 26 or @as(usize, @intCast(msg_len)) > packet.len) return BSONError.InvalidDocumentSize;
    const req_id = std.mem.readInt(i32, packet[4..8], .little);
    const resp_to = std.mem.readInt(i32, packet[8..12], .little);
    const opcode = std.mem.readInt(i32, packet[12..16], .little);
    if (opcode != OP_MSG_OPCODE) return BSONError.UnsupportedType;
    const flags = std.mem.readInt(u32, packet[16..20], .little);
    if (packet[20] != 0) return BSONError.UnsupportedType;
    const body_len = try getInt32LE(packet, 21);
    if (body_len < MIN_BSON_DOCUMENT_SIZE or 21 + @as(usize, @intCast(body_len)) > @as(usize, @intCast(msg_len))) {
        return BSONError.InvalidDocumentSize;
    }
    return OpMsgFrame {
        request_id: req_id,
        response_to: resp_to,
        flags: flags,
        body_bson: packet[21..(21 + @as(usize, @intCast(body_len)))],
    };
}
