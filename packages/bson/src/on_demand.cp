// Zero-copy On-Demand BSON Document and Array reader.
// Mirrors upstream `src/parser/on_demand/` for O(1) lazy field lookup without full tree deserialization.
const std = @import("std");
import { BSONError } from "./error.cp";
import {
    MIN_BSON_DOCUMENT_SIZE,
    BSON_DATA_NUMBER,
    BSON_DATA_STRING,
    BSON_DATA_OBJECT,
    BSON_DATA_ARRAY,
    BSON_DATA_BINARY,
    BSON_DATA_OID,
    BSON_DATA_BOOLEAN,
    BSON_DATA_DATE,
    BSON_DATA_NULL,
    BSON_DATA_INT,
    BSON_DATA_TIMESTAMP,
    BSON_DATA_LONG,
    BSON_DATA_DECIMAL128,
    BSON_BINARY_SUBTYPE_BYTE_ARRAY,
} from "./constants.cp";
import {
    getInt32LE,
    getInt64LE,
    getUint64LE,
    getFloat64LE,
    parseUtf8,
} from "./byte_utils.cp";
import { ObjectId } from "./objectid.cp";
import { Long } from "./long.cp";
import { Decimal128 } from "./decimal128.cp";
import { Binary } from "./binary.cp";
import { Timestamp } from "./types.cp";
import { BSONElementSpan, parseToElements } from "./deserializer.cp";

/// Zero-copy view over a raw BSON document buffer with indexed `BSONElementSpan` table.
pub struct OnDemandDocument {
    pub bytes: []const u8,
    pub start_offset: usize,
    pub byte_length: usize,
    pub spans: []BSONElementSpan,
    alloc: std.mem.Allocator,

    /// Scan `bytes` starting at `start_offset` and build an `OnDemandDocument`.
    pub static fn init(alloc: std.mem.Allocator, bytes: []const u8, start_offset: usize): !OnDemandDocument {
        if (start_offset + MIN_BSON_DOCUMENT_SIZE > bytes.len) return BSONError.BufferTooShort;
        const raw_size = try getInt32LE(bytes, start_offset);
        if (raw_size < MIN_BSON_DOCUMENT_SIZE) return BSONError.InvalidDocumentSize;
        const doc_len: usize = @intCast(raw_size);
        if (start_offset + doc_len > bytes.len) return BSONError.InvalidDocumentSize;
        const spans = try parseToElements(alloc, bytes, start_offset);
        return OnDemandDocument {
            bytes: bytes,
            start_offset: start_offset,
            byte_length: doc_len,
            spans: spans,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.spans); }
    }

    pub fn count(): usize {
        return _.spans.len;
    }

    pub fn isEmpty(): bool {
        return _.spans.len == 0;
    }

    /// Find the first element span matching `key` (returns `null` if absent).
    pub fn findSpan(key: []const u8): BSONElementSpan? {
        for (sp of _.spans) {
            if (std.mem.eql(u8, sp.nameSlice(_.bytes), key)) return sp;
        }
        return null;
    }

    /// Return true if `key` exists in this document.
    pub fn has(key: []const u8): bool {
        return _.findSpan(key) != null;
    }

    /// Return the BSON type byte of `key`, or `null` if absent.
    pub fn typeOf(key: []const u8): u8? {
        if (sp := _.findSpan(key)) return sp.type_byte;
        return null;
    }

    /// List all top-level field names as zero-copy slices into `bytes`.
    pub fn keys(alloc: std.mem.Allocator): ![][]const u8 {
        let out = try unsafe { alloc.alloc([]const u8, _.spans.len) };
        for (i of 0.._.spans.len) out[i] = _.spans[i].nameSlice(_.bytes);
        return out;
    }

    /// Read an Int32 field lazily.
    pub fn getInt32(key: []const u8): !i32? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_INT) return BSONError.UnsupportedType;
        return try getInt32LE(_.bytes, sp.value_offset);
    }

    /// Read a 64-bit Long field lazily.
    pub fn getLong(key: []const u8): !Long? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_LONG) return BSONError.UnsupportedType;
        return try Long.fromBytesLE(_.bytes[sp.value_offset..(sp.value_offset + 8)], false);
    }

    /// Read a 64-bit Double field lazily.
    pub fn getDouble(key: []const u8): !f64? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_NUMBER) return BSONError.UnsupportedType;
        return try getFloat64LE(_.bytes, sp.value_offset);
    }

    /// Read a Boolean field lazily.
    pub fn getBool(key: []const u8): !bool? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_BOOLEAN) return BSONError.UnsupportedType;
        const b = _.bytes[sp.value_offset];
        if (b != 0 and b != 1) return BSONError.InvalidBoolean;
        return b == 1;
    }

    /// Read a UTF-8 String field lazily (zero-copy slice into `bytes`).
    pub fn getString(key: []const u8, validate_utf8: bool): !([]const u8)? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_STRING) return BSONError.UnsupportedType;
        const slen = try getInt32LE(_.bytes, sp.value_offset);
        if (slen <= 0) return BSONError.InvalidStringLength;
        const ulen: usize = @intCast(slen);
        const start = sp.value_offset + 4;
        if (_.bytes[start + ulen - 1] != 0) return BSONError.MissingNullTerminator;
        return try parseUtf8(_.bytes, start, start + ulen - 1, validate_utf8);
    }

    /// Read an ObjectId field lazily.
    pub fn getObjectId(key: []const u8): !ObjectId? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_OID) return BSONError.UnsupportedType;
        return try ObjectId.fromBytes(_.bytes[sp.value_offset..(sp.value_offset + 12)]);
    }

    /// Read a DateTime (UTC ms) field lazily.
    pub fn getDateTime(key: []const u8): !i64? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_DATE) return BSONError.UnsupportedType;
        return try getInt64LE(_.bytes, sp.value_offset);
    }

    /// Read a Timestamp field lazily.
    pub fn getTimestamp(key: []const u8): !Timestamp? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_TIMESTAMP) return BSONError.UnsupportedType;
        return Timestamp.fromU64(try getUint64LE(_.bytes, sp.value_offset));
    }

    /// Read a Decimal128 field lazily.
    pub fn getDecimal128(key: []const u8): !Decimal128? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_DECIMAL128) return BSONError.UnsupportedType;
        return try Decimal128.fromBytes(_.bytes[sp.value_offset..(sp.value_offset + 16)]);
    }

    /// Read a Binary field lazily (zero-copy payload slice into `bytes`).
    pub fn getBinary(key: []const u8): !Binary? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_BINARY) return BSONError.UnsupportedType;
        let blen: usize = @intCast(try getInt32LE(_.bytes, sp.value_offset));
        const sub_type = _.bytes[sp.value_offset + 4];
        let payload_start = sp.value_offset + 5;
        if (sub_type == BSON_BINARY_SUBTYPE_BYTE_ARRAY) {
            if (blen < 4) return BSONError.InvalidBinaryLength;
            const inner_len = try getInt32LE(_.bytes, payload_start);
            if (inner_len < 0 or @as(usize, @intCast(inner_len)) != blen - 4) return BSONError.InvalidBinaryLength;
            blen = @intCast(inner_len);
            payload_start += 4;
        }
        return Binary.init(_.bytes[payload_start..(payload_start + blen)], sub_type);
    }

    /// Return true if field `key` is BSON Null.
    pub fn isNull(key: []const u8): bool {
        if (sp := _.findSpan(key)) return sp.type_byte == BSON_DATA_NULL;
        return false;
    }

    /// Open a nested subdocument lazily without copying.
    pub fn getSubdocument(alloc: std.mem.Allocator, key: []const u8): !OnDemandDocument? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_OBJECT) return BSONError.UnsupportedType;
        return try OnDemandDocument.init(alloc, _.bytes, sp.value_offset);
    }

    /// Open a nested array lazily without copying.
    pub fn getArray(alloc: std.mem.Allocator, key: []const u8): !OnDemandDocument? {
        const sp = _.findSpan(key) orelse return null;
        if (sp.type_byte != BSON_DATA_ARRAY) return BSONError.UnsupportedType;
        return try OnDemandDocument.init(alloc, _.bytes, sp.value_offset);
    }

    /// Return the raw BSON bytes of this document slice.
    pub fn rawSlice(): []const u8 {
        return _.bytes[_.start_offset..(_.start_offset + _.byte_length)];
    }
}

/// Recursively validate a raw BSON document buffer (sizes, NUL terminators, types, UTF-8)
/// without allocating a full DOM tree.
pub fn validateRawBSON(alloc: std.mem.Allocator, bytes: []const u8, validate_utf8: bool): !void {
    try validateRawBSONAt(alloc, bytes, 0, validate_utf8, 0);
}

fn validateRawBSONAt(
    alloc: std.mem.Allocator,
    bytes: []const u8,
    offset: usize,
    validate_utf8: bool,
    depth: usize,
): !void {
    if (depth > 128) return BSONError.SizeExceeded;
    const spans = try parseToElements(alloc, bytes, offset);
    defer { unsafe { alloc.free(spans); } }
    for (sp of spans) {
        if (validate_utf8 and !std.unicode.utf8ValidateSlice(sp.nameSlice(bytes))) {
            return BSONError.InvalidUtf8;
        }
        if (sp.type_byte == BSON_DATA_STRING and validate_utf8) {
            const slen = try getInt32LE(bytes, sp.value_offset);
            if (slen <= 0) return BSONError.InvalidStringLength;
            const start = sp.value_offset + 4;
            const ulen: usize = @intCast(slen);
            if (bytes[start + ulen - 1] != 0) return BSONError.MissingNullTerminator;
            if (!std.unicode.utf8ValidateSlice(bytes[start..(start + ulen - 1)])) return BSONError.InvalidUtf8;
        } else if (sp.type_byte == BSON_DATA_BOOLEAN) {
            const b = bytes[sp.value_offset];
            if (b != 0 and b != 1) return BSONError.InvalidBoolean;
        } else if (sp.type_byte == BSON_DATA_OBJECT or sp.type_byte == BSON_DATA_ARRAY) {
            try validateRawBSONAt(alloc, bytes, sp.value_offset, validate_utf8, depth + 1);
        }
    }
}
