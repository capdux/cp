// quick-protobuf/src/reader.cp
// Protobuf binary deserialization (`BytesReader` & owned `Reader`)
// matching crates.io/quick-protobuf@0.8.1 (src/reader.rs).

const std = @import("std");
import { readU32LE, readU64LE } from "cap:bin";
import { isValidUtf8 } from "cap:utf8";
import { PbError, PbErrorSet } from "./errors.cp";
import {
    WIRE_TYPE_VARINT,
    WIRE_TYPE_FIXED64,
    WIRE_TYPE_LENGTH_DELIMITED,
    WIRE_TYPE_START_GROUP,
    WIRE_TYPE_END_GROUP,
    WIRE_TYPE_FIXED32,
    zigzagDecode32,
    zigzagDecode64,
} from "./sizeofs.cp";
import { FieldHeader, UnknownField } from "./message.cp";

/// Callback signature for reading a nested message from a `BytesReader`.
pub type ReadMessageFn = *const fn (ctx: *anyopaque, reader: *BytesReader, bytes: []const u8) !void;

/// Callback signature for reading a map key or value from a `BytesReader`.
pub type ReadMapFieldFn = *const fn (ctx: *anyopaque, reader: *BytesReader, bytes: []const u8) !void;

/// Zero-copy cursor over a protobuf wire-format byte slice (`quick_protobuf::BytesReader`).
pub struct BytesReader {
    pub start: usize,
    pub end: usize,
    pub last_error: PbError,

    /// Creates a new `BytesReader` over `bytes`.
    pub static fn fromBytes(bytes: []const u8): BytesReader {
        return BytesReader {
            start: 0,
            end: bytes.len,
            last_error: PbError.ok(),
        };
    }

    /// Creates a `BytesReader` covering a sub-range `[start, end)`.
    pub static fn fromRange(start: usize, end: usize): BytesReader {
        return BytesReader {
            start: start,
            end: end,
            last_error: PbError.ok(),
        };
    }

    /// Records a structured error and returns the corresponding Zig error.
    fn fail(*_, err: PbError): PbErrorSet {
        _.last_error = err;
        return err.toErrorSet();
    }

    /// Reads the next protobuf field tag (varint32).
    pub fn nextTag(*_, bytes: []const u8): !u32 {
        return _.readVarint32(bytes);
    }

    /// Reads the next protobuf field tag and splits it into `FieldHeader`.
    pub fn nextHeader(*_, bytes: []const u8): !FieldHeader {
        const tag = try _.readVarint32(bytes);
        return FieldHeader.fromTag(tag);
    }

    /// Reads a single raw byte from the buffer.
    pub fn readU8(*_, bytes: []const u8): !u8 {
        if (_.start >= _.end or _.start >= bytes.len) {
            return _.fail(PbError.unexpectedEndOfBuffer());
        }
        const b = bytes[_.start];
        _.start += 1;
        return b;
    }

    /// Reads a varint-encoded u32 (with Google protobuf 10-byte negative-int32 compatibility).
    pub fn readVarint32(*_, bytes: []const u8): !u32 {
        let b = try _.readU8(bytes);
        if ((b & 0x80) == 0) {
            return b as u32;
        }
        let r: u32 = (b & 0x7F) as u32;

        b = try _.readU8(bytes);
        r |= ((b & 0x7F) as u32) << 7;
        if ((b & 0x80) == 0) {
            return r;
        }

        b = try _.readU8(bytes);
        r |= ((b & 0x7F) as u32) << 14;
        if ((b & 0x80) == 0) {
            return r;
        }

        b = try _.readU8(bytes);
        r |= ((b & 0x7F) as u32) << 21;
        if ((b & 0x80) == 0) {
            return r;
        }

        b = try _.readU8(bytes);
        r |= ((b & 0x0F) as u32) << 28;
        if ((b & 0x80) == 0) {
            return r;
        }

        // Negative i32 values are sign-extended to 10-byte varints in protobuf wire format.
        let extra: usize = 0;
        while (extra < 5) {
            const nb = try _.readU8(bytes);
            if ((nb & 0x80) == 0) {
                return r;
            }
            extra += 1;
        }

        return _.fail(PbError.varint());
    }

    /// Reads a varint-encoded u64 (up to 10 bytes).
    pub fn readVarint64(*_, bytes: []const u8): !u64 {
        let b = try _.readU8(bytes);
        if ((b & 0x80) == 0) {
            return b as u64;
        }
        let r0: u32 = (b & 0x7F) as u32;

        b = try _.readU8(bytes);
        r0 |= ((b & 0x7F) as u32) << 7;
        if ((b & 0x80) == 0) {
            return r0 as u64;
        }

        b = try _.readU8(bytes);
        r0 |= ((b & 0x7F) as u32) << 14;
        if ((b & 0x80) == 0) {
            return r0 as u64;
        }

        b = try _.readU8(bytes);
        r0 |= ((b & 0x7F) as u32) << 21;
        if ((b & 0x80) == 0) {
            return r0 as u64;
        }

        // part 1
        b = try _.readU8(bytes);
        let r1: u32 = (b & 0x7F) as u32;
        if ((b & 0x80) == 0) {
            return (r0 as u64) | ((r1 as u64) << 28);
        }

        b = try _.readU8(bytes);
        r1 |= ((b & 0x7F) as u32) << 7;
        if ((b & 0x80) == 0) {
            return (r0 as u64) | ((r1 as u64) << 28);
        }

        b = try _.readU8(bytes);
        r1 |= ((b & 0x7F) as u32) << 14;
        if ((b & 0x80) == 0) {
            return (r0 as u64) | ((r1 as u64) << 28);
        }

        b = try _.readU8(bytes);
        r1 |= ((b & 0x7F) as u32) << 21;
        if ((b & 0x80) == 0) {
            return (r0 as u64) | ((r1 as u64) << 28);
        }

        // part 2
        b = try _.readU8(bytes);
        let r2: u32 = (b & 0x7F) as u32;
        if ((b & 0x80) == 0) {
            return ((r0 as u64) | ((r1 as u64) << 28)) | ((r2 as u64) << 56);
        }

        b = try _.readU8(bytes);
        r2 |= (b as u32) << 7;
        if ((b & 0x80) == 0) {
            return ((r0 as u64) | ((r1 as u64) << 28)) | ((r2 as u64) << 56);
        }

        return _.fail(PbError.varint());
    }

    /// Reads int32 (varint).
    pub fn readInt32(*_, bytes: []const u8): !i32 {
        const u = try _.readVarint32(bytes);
        return @bitCast(u);
    }

    /// Reads int64 (varint).
    pub fn readInt64(*_, bytes: []const u8): !i64 {
        const u = try _.readVarint64(bytes);
        return @bitCast(u);
    }

    /// Reads uint32 (varint).
    pub fn readUint32(*_, bytes: []const u8): !u32 {
        return _.readVarint32(bytes);
    }

    /// Reads uint64 (varint).
    pub fn readUint64(*_, bytes: []const u8): !u64 {
        return _.readVarint64(bytes);
    }

    /// Reads sint32 (ZigZag-encoded varint).
    pub fn readSint32(*_, bytes: []const u8): !i32 {
        const n = try _.readVarint32(bytes);
        return zigzagDecode32(n);
    }

    /// Reads sint64 (ZigZag-encoded varint).
    pub fn readSint64(*_, bytes: []const u8): !i64 {
        const n = try _.readVarint64(bytes);
        return zigzagDecode64(n);
    }

    /// Reads fixed32 (little-endian u32).
    pub fn readFixed32(*_, bytes: []const u8): !u32 {
        if (_.len() < 4 or _.start + 4 > bytes.len) {
            return _.fail(PbError.unexpectedEndOfBuffer());
        }
        const v = readU32LE(bytes, _.start) ?? return _.fail(PbError.unexpectedEndOfBuffer());
        _.start += 4;
        return v;
    }

    /// Reads fixed64 (little-endian u64).
    pub fn readFixed64(*_, bytes: []const u8): !u64 {
        if (_.len() < 8 or _.start + 8 > bytes.len) {
            return _.fail(PbError.unexpectedEndOfBuffer());
        }
        const v = readU64LE(bytes, _.start) ?? return _.fail(PbError.unexpectedEndOfBuffer());
        _.start += 8;
        return v;
    }

    /// Reads sfixed32 (little-endian i32).
    pub fn readSfixed32(*_, bytes: []const u8): !i32 {
        const u = try _.readFixed32(bytes);
        return @bitCast(u);
    }

    /// Reads sfixed64 (little-endian i64).
    pub fn readSfixed64(*_, bytes: []const u8): !i64 {
        const u = try _.readFixed64(bytes);
        return @bitCast(u);
    }

    /// Reads float (little-endian IEEE 754 f32).
    pub fn readFloat(*_, bytes: []const u8): !f32 {
        const u = try _.readFixed32(bytes);
        return @bitCast(u);
    }

    /// Reads double (little-endian IEEE 754 f64).
    pub fn readDouble(*_, bytes: []const u8): !f64 {
        const u = try _.readFixed64(bytes);
        return @bitCast(u);
    }

    /// Reads bool (varint, non-zero is true).
    pub fn readBool(*_, bytes: []const u8): !bool {
        const v = try _.readVarint32(bytes);
        return v != 0;
    }

    /// Reads enum value as i32.
    pub fn readEnum(*_, bytes: []const u8): !i32 {
        return _.readInt32(bytes);
    }

    /// Reads a length-delimited raw byte slice without copying.
    pub fn readBytes(*_, bytes: []const u8): ![]const u8 {
        const byte_len: usize = (try _.readVarint32(bytes)) as usize;
        if (_.len() < byte_len or _.start + byte_len > bytes.len) {
            return _.fail(PbError.unexpectedEndOfBuffer());
        }
        const slice = bytes[_.start .. _.start + byte_len];
        _.start += byte_len;
        return slice;
    }

    /// Reads a length-delimited UTF-8 string slice (strict RFC 3629 validation via `cap:utf8`).
    pub fn readString(*_, bytes: []const u8): ![]const u8 {
        const slice = try _.readBytes(bytes);
        if (!isValidUtf8(slice)) {
            return _.fail(PbError.utf8());
        }
        return slice;
    }

    /// Creates a bounded sub-reader for the next length-delimited payload and advances this cursor past it.
    pub fn readSubReader(*_, bytes: []const u8): !BytesReader {
        const sub_len: usize = (try _.readVarint32(bytes)) as usize;
        if (_.len() < sub_len or _.start + sub_len > bytes.len) {
            return _.fail(PbError.unexpectedEndOfBuffer());
        }
        const sub_start = _.start;
        _.start += sub_len;
        return BytesReader.fromRange(sub_start, sub_start + sub_len);
    }

    /// Reads a length-delimited nested message via callback.
    pub fn readMessage(*_, bytes: []const u8, ctx: *anyopaque, read_fn: ReadMessageFn): !void {
        const msg_len: usize = (try _.readVarint32(bytes)) as usize;
        return _.readMessageByLen(bytes, msg_len, ctx, read_fn);
    }

    /// Reads a nested message of known length `msg_len` (without reading a length prefix).
    pub fn readMessageByLen(
        *_,
        bytes: []const u8,
        msg_len: usize,
        ctx: *anyopaque,
        read_fn: ReadMessageFn,
    ): !void {
        if (_.len() < msg_len or _.start + msg_len > bytes.len) {
            return _.fail(PbError.unexpectedEndOfBuffer());
        }
        const saved_end = _.end;
        _.end = _.start + msg_len;
        read_fn(ctx, _, bytes) catch |e| {
            _.end = saved_end;
            return e;
        };
        _.start = _.end;
        _.end = saved_end;
    }

    /// Reads a protobuf map entry (length-delimited submessage with field 1 = key, field 2 = value).
    pub fn readMapEntry(
        *_,
        bytes: []const u8,
        key_ctx: *anyopaque,
        read_key: ReadMapFieldFn,
        val_ctx: *anyopaque,
        read_val: ReadMapFieldFn,
    ): !void {
        let sub = try _.readSubReader(bytes);
        while (!sub.isEof()) {
            const t = try sub.readU8(bytes);
            const field_num = t >> 3;
            if (field_num == 1) {
                try read_key(key_ctx, &sub, bytes);
            } else if (field_num == 2) {
                try read_val(val_ctx, &sub, bytes);
            } else {
                return _.fail(PbError.mapTag(field_num));
            }
        }
    }

    /// Reads a packed repeated `int32` field into an owned slice.
    pub fn readPackedInt32(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]i32 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(i32) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readInt32(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `int64` field into an owned slice.
    pub fn readPackedInt64(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]i64 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(i64) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readInt64(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `uint32` field into an owned slice.
    pub fn readPackedUint32(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]u32 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(u32) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readUint32(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `uint64` field into an owned slice.
    pub fn readPackedUint64(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]u64 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(u64) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readUint64(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `sint32` field into an owned slice.
    pub fn readPackedSint32(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]i32 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(i32) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readSint32(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `sint64` field into an owned slice.
    pub fn readPackedSint64(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]i64 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(i64) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readSint64(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `fixed32` field into an owned slice.
    pub fn readPackedFixed32(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]u32 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(u32) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readFixed32(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `fixed64` field into an owned slice.
    pub fn readPackedFixed64(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]u64 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(u64) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readFixed64(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `float` field into an owned slice.
    pub fn readPackedFloat(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]f32 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(f32) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readFloat(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `double` field into an owned slice.
    pub fn readPackedDouble(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]f64 {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(f64) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readDouble(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Reads a packed repeated `bool` field into an owned slice.
    pub fn readPackedBool(*_, allocator: std.mem.Allocator, bytes: []const u8): ![]bool {
        let sub = try _.readSubReader(bytes);
        let list: std.ArrayList(bool) = .empty;
        errdefer list.deinit(allocator);
        while (!sub.isEof()) {
            const v = try sub.readBool(bytes);
            try list.append(allocator, v);
        }
        return list.toOwnedSlice(allocator);
    }

    /// Skips an unknown field based on its tag value (wire type in low 3 bits).
    pub fn readUnknown(*_, bytes: []const u8, tag_value: u32): !void {
        const wt: u8 = (tag_value & 0x7) as u8;
        let offset: usize = 0;
        if (wt == WIRE_TYPE_VARINT) {
            * = try _.readVarint64(bytes);
            return;
        } else if (wt == WIRE_TYPE_FIXED64) {
            offset = 8;
        } else if (wt == WIRE_TYPE_FIXED32) {
            offset = 4;
        } else if (wt == WIRE_TYPE_LENGTH_DELIMITED) {
            const raw_len = try _.readVarint64(bytes);
            if (raw_len > std.math.maxInt(usize)) {
                return _.fail(PbError.varint());
            }
            offset = @intCast(raw_len);
        } else if (wt == WIRE_TYPE_START_GROUP or wt == WIRE_TYPE_END_GROUP) {
            return _.fail(PbError.deprecated("group"));
        } else {
            return _.fail(PbError.unknownWireType(wt));
        }

        if (_.end - _.start < offset) {
            return _.fail(PbError.varint());
        }
        _.start += offset;
    }

    /// Captures an unknown field value into an `UnknownField` for preservation/roundtripping.
    pub fn captureUnknown(*_, bytes: []const u8, tag_value: u32): !UnknownField {
        const wt: u8 = (tag_value & 0x7) as u8;
        const field_num: u32 = tag_value >> 3;
        if (wt == WIRE_TYPE_VARINT) {
            const v = try _.readVarint64(bytes);
            return UnknownField.fromVarint(field_num, v);
        } else if (wt == WIRE_TYPE_FIXED64) {
            const v = try _.readFixed64(bytes);
            return UnknownField.fromFixed64(field_num, v);
        } else if (wt == WIRE_TYPE_FIXED32) {
            const v = try _.readFixed32(bytes);
            return UnknownField.fromFixed32(field_num, v);
        } else if (wt == WIRE_TYPE_LENGTH_DELIMITED) {
            const data = try _.readBytes(bytes);
            return UnknownField.fromBytes(field_num, data);
        } else if (wt == WIRE_TYPE_START_GROUP or wt == WIRE_TYPE_END_GROUP) {
            return _.fail(PbError.deprecated("group"));
        }
        return _.fail(PbError.unknownWireType(wt));
    }

    /// Returns the number of unread bytes remaining in this reader's window.
    pub fn len(): usize {
        return _.end - _.start;
    }

    /// Returns true if all bytes in this reader's window have been consumed.
    pub fn isEof(): bool {
        return _.start == _.end;
    }

    /// Advances the cursor directly to the end of the current window.
    pub fn readToEnd(*_) {
        _.start = _.end;
    }

    /// Returns the unread slice of `bytes` remaining in this reader's window.
    pub fn remaining(bytes: []const u8): []const u8 {
        if (_.start >= _.end or _.start >= bytes.len) {
            return "";
        }
        const hi = if (_.end < bytes.len) _.end else bytes.len;
        return bytes[_.start..hi];
    }
}

/// Owned-buffer protobuf reader (`quick_protobuf::Reader`).
pub struct Reader {
    pub allocator: std.mem.Allocator,
    pub buf: []u8,
    pub inner_reader: BytesReader,

    /// Creates a `Reader` by taking ownership of `owned_buf`.
    pub static fn fromOwnedBytes(allocator: std.mem.Allocator, owned_buf: []u8): Reader {
        return Reader {
            allocator: allocator,
            buf: owned_buf,
            inner_reader: BytesReader.fromBytes(owned_buf),
        };
    }

    /// Creates a `Reader` by copying `slice` into an owned buffer.
    pub static fn fromSlice(allocator: std.mem.Allocator, slice: []const u8): !Reader {
        const dup = allocator.dupe(u8, slice) catch return PbErrorSet.OutOfMemory;
        return Reader.fromOwnedBytes(allocator, dup);
    }

    pub fn deinit(*_) {
        _.allocator.free(_.buf);
        _.buf = &.{};
    }

    /// Returns a mutable pointer to the inner `BytesReader`.
    pub fn inner(*_): *BytesReader {
        return &_.inner_reader;
    }

    /// Returns the immutable backing byte slice.
    pub fn buffer(): []const u8 {
        return _.buf;
    }

    /// Runs a message-read callback against the owned buffer and inner cursor.
    pub fn read(*_, ctx: *anyopaque, read_fn: ReadMessageFn): !void {
        return read_fn(ctx, &_.inner_reader, _.buf);
    }
}

/// Deserializes a length-delimited message from `bytes` via `read_fn`.
pub fn deserializeFromSlice(bytes: []const u8, ctx: *anyopaque, read_fn: ReadMessageFn): !void {
    let reader = BytesReader.fromBytes(bytes);
    return reader.readMessage(bytes, ctx, read_fn);
}

export {
    ReadMessageFn,
    ReadMapFieldFn,
    BytesReader,
    Reader,
    deserializeFromSlice,
};
