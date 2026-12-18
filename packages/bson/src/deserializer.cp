// BSON 1.1 binary deserializer, stream deserializer, and zero-copy on-demand element scanner.
// Mirrors upstream `src/parser/deserializer.ts` and `src/parser/on_demand/parse_to_elements.ts`.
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
    BSON_DATA_DBPOINTER,
    BSON_DATA_CODE,
    BSON_DATA_SYMBOL,
    BSON_DATA_CODE_W_SCOPE,
    BSON_DATA_INT,
    BSON_DATA_TIMESTAMP,
    BSON_DATA_LONG,
    BSON_DATA_DECIMAL128,
    BSON_DATA_MIN_KEY,
    BSON_DATA_MAX_KEY,
    BSON_BINARY_SUBTYPE_BYTE_ARRAY,
} from "./constants.cp";
import {
    getInt32LE,
    getInt64LE,
    getUint64LE,
    getFloat64LE,
    findNullTerminator,
    parseUtf8,
} from "./byte_utils.cp";
import { ObjectId } from "./objectid.cp";
import { Long } from "./long.cp";
import { Decimal128 } from "./decimal128.cp";
import { Binary } from "./binary.cp";
import {
    Int32,
    Double,
    Timestamp,
    BSONRegExp,
    BSONSymbol,
    Code,
    DBPointer,
    MinKey,
    MaxKey,
    BSONElement,
    BSONDocument,
    BSONValue,
} from "./types.cp";

/// Configuration options for BSON deserialization.
pub struct DeserializeOptions {
    /// Allow input buffer to contain extra bytes beyond the BSON document size.
    pub allow_object_smaller_than_buffer_size: bool = false,
    /// Validate all UTF-8 strings strictly (default: `true`).
    pub validate_utf8: bool = true,
    /// Maximum nesting depth allowed.
    pub max_depth: usize = 128,

    pub static fn default(): DeserializeOptions {
        return .{};
    }
}

/// Arena-owned result of `deserialize()`. Call `deinit()` to release all memory.
pub struct ParsedBSON {
    pub doc: BSONDocument,
    arena: std.heap.ArenaAllocator,

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn get(key: []const u8): BSONValue? {
        return _.doc.get(key);
    }

    pub fn has(key: []const u8): bool {
        return _.doc.has(key);
    }
}

/// Arena-owned result of `deserializeStream()`.
pub struct ParsedBSONStream {
    pub docs: []const BSONDocument,
    pub next_index: usize,
    arena: std.heap.ArenaAllocator,

    pub fn deinit(*_) {
        _.arena.deinit();
    }
}

fn readBSONString(arena: std.mem.Allocator, buf: []const u8, pos: *usize, doc_end: usize, validate_utf8: bool): ![]const u8 {
    if (pos.* + 4 > doc_end) return BSONError.BufferTooShort;
    const raw_len = try getInt32LE(buf, pos.*);
    pos.* += 4;
    if (raw_len <= 0) return BSONError.InvalidStringLength;
    const ulen: usize = @intCast(raw_len);
    if (pos.* + ulen > doc_end) return BSONError.InvalidStringLength;
    if (buf[pos.* + ulen - 1] != 0) return BSONError.MissingNullTerminator;
    const str_slice = try parseUtf8(buf, pos.*, pos.* + ulen - 1, validate_utf8);
    pos.* += ulen;
    return try arena.dupe(u8, str_slice);
}

fn readDocumentAt(
    arena: std.mem.Allocator,
    buf: []const u8,
    start: usize,
    options: DeserializeOptions,
    depth: usize,
    out_end: *usize,
): !BSONDocument {
    if (depth > options.max_depth) return BSONError.SizeExceeded;
    if (start + MIN_BSON_DOCUMENT_SIZE > buf.len) return BSONError.BufferTooShort;

    const raw_size = try getInt32LE(buf, start);
    if (raw_size < MIN_BSON_DOCUMENT_SIZE) return BSONError.InvalidDocumentSize;
    const doc_size: usize = @intCast(raw_size);
    if (doc_size > MAX_BSON_SIZE or start + doc_size > buf.len) return BSONError.InvalidDocumentSize;

    const doc_end = start + doc_size;
    if (buf[doc_end - 1] != 0) return BSONError.MissingNullTerminator;

    let elements: std.ArrayListUnmanaged(BSONElement) = .empty;
    let pos = start + 4;

    while (pos < doc_end - 1) {
        const type_byte = buf[pos];
        pos += 1;
        if (type_byte == 0) break;

        const nul_pos = try findNullTerminator(buf, pos, doc_end);
        const key_slice = try parseUtf8(buf, pos, nul_pos, options.validate_utf8);
        const key = try arena.dupe(u8, key_slice);
        pos = nul_pos + 1;

        const val = try readValueByType(arena, buf, &pos, doc_end, type_byte, options, depth);
        try elements.append(arena, BSONElement { key: key, val: val });
    }

    if (pos != doc_end - 1 or buf[pos] != 0) return BSONError.MissingNullTerminator;
    out_end.* = doc_end;
    return BSONDocument { elements: try elements.toOwnedSlice(arena) };
}

fn readArrayAt(
    arena: std.mem.Allocator,
    buf: []const u8,
    start: usize,
    options: DeserializeOptions,
    depth: usize,
    out_end: *usize,
): ![]const BSONValue {
    const sub_doc = try readDocumentAt(arena, buf, start, options, depth, out_end);
    let items = try arena.alloc(BSONValue, sub_doc.elements.len);
    for (i of 0..sub_doc.elements.len) {
        items[i] = sub_doc.elements[i].val;
    }
    return items;
}

fn readValueByType(
    arena: std.mem.Allocator,
    buf: []const u8,
    pos: *usize,
    doc_end: usize,
    type_byte: u8,
    options: DeserializeOptions,
    depth: usize,
): !BSONValue {
    switch (type_byte) {
        BSON_DATA_NUMBER => {
            if (pos.* + 8 > doc_end) return BSONError.BufferTooShort;
            const f = try getFloat64LE(buf, pos.*);
            pos.* += 8;
            return .{ .double = Double.init(f) };
        },
        BSON_DATA_STRING => {
            const s = try readBSONString(arena, buf, pos, doc_end, options.validate_utf8);
            return .{ .string = s };
        },
        BSON_DATA_OBJECT => {
            let sub_end: usize = 0;
            const doc = try readDocumentAt(arena, buf, pos.*, options, depth + 1, &sub_end);
            pos.* = sub_end;
            return .{ .document = doc };
        },
        BSON_DATA_ARRAY => {
            let sub_end: usize = 0;
            const arr = try readArrayAt(arena, buf, pos.*, options, depth + 1, &sub_end);
            pos.* = sub_end;
            return .{ .array = arr };
        },
        BSON_DATA_BINARY => {
            if (pos.* + 5 > doc_end) return BSONError.BufferTooShort;
            const raw_len = try getInt32LE(buf, pos.*);
            pos.* += 4;
            if (raw_len < 0) return BSONError.InvalidBinaryLength;
            let bin_len: usize = @intCast(raw_len);
            const sub_type = buf[pos.*];
            pos.* += 1;
            if (pos.* + bin_len > doc_end) return BSONError.InvalidBinaryLength;
            if (sub_type == BSON_BINARY_SUBTYPE_BYTE_ARRAY) {
                if (bin_len < 4) return BSONError.InvalidBinaryLength;
                const inner_len = try getInt32LE(buf, pos.*);
                pos.* += 4;
                if (inner_len < 0 or @as(usize, @intCast(inner_len)) != bin_len - 4) {
                    return BSONError.InvalidBinaryLength;
                }
                bin_len = @intCast(inner_len);
            }
            const data = try arena.dupe(u8, buf[pos.*..(pos.* + bin_len)]);
            pos.* += bin_len;
            return .{ .binary = Binary.init(data, sub_type) };
        },
        BSON_DATA_UNDEFINED => return .undefined_val,
        BSON_DATA_OID => {
            if (pos.* + 12 > doc_end) return BSONError.BufferTooShort;
            const oid = try ObjectId.fromBytes(buf[pos.*..(pos.* + 12)]);
            pos.* += 12;
            return .{ .object_id = oid };
        },
        BSON_DATA_BOOLEAN => {
            if (pos.* + 1 > doc_end) return BSONError.BufferTooShort;
            const b = buf[pos.*];
            pos.* += 1;
            if (b != 0 and b != 1) return BSONError.InvalidBoolean;
            return .{ .boolean = b == 1 };
        },
        BSON_DATA_DATE => {
            if (pos.* + 8 > doc_end) return BSONError.BufferTooShort;
            const ms = try getInt64LE(buf, pos.*);
            pos.* += 8;
            return .{ .datetime = ms };
        },
        BSON_DATA_NULL => return .null_val,
        BSON_DATA_REGEXP => {
            const p_end = try findNullTerminator(buf, pos.*, doc_end);
            const pat = try arena.dupe(u8, try parseUtf8(buf, pos.*, p_end, options.validate_utf8));
            pos.* = p_end + 1;
            const o_end = try findNullTerminator(buf, pos.*, doc_end);
            const opts = try arena.dupe(u8, try parseUtf8(buf, pos.*, o_end, options.validate_utf8));
            pos.* = o_end + 1;
            return .{ .regexp = BSONRegExp { pattern: pat, options: opts } };
        },
        BSON_DATA_DBPOINTER => {
            const ns = try readBSONString(arena, buf, pos, doc_end, options.validate_utf8);
            if (pos.* + 12 > doc_end) return BSONError.BufferTooShort;
            const oid = try ObjectId.fromBytes(buf[pos.*..(pos.* + 12)]);
            pos.* += 12;
            return .{ .db_pointer = DBPointer { namespace: ns, oid: oid } };
        },
        BSON_DATA_CODE => {
            const code_str = try readBSONString(arena, buf, pos, doc_end, options.validate_utf8);
            return .{ .code = Code.init(code_str, null) };
        },
        BSON_DATA_SYMBOL => {
            const sym = try readBSONString(arena, buf, pos, doc_end, options.validate_utf8);
            return .{ .symbol = BSONSymbol.init(sym) };
        },
        BSON_DATA_CODE_W_SCOPE => {
            if (pos.* + 4 > doc_end) return BSONError.BufferTooShort;
            const cws_start = pos.*;
            const total_len = try getInt32LE(buf, pos.*);
            pos.* += 4;
            if (total_len < 14 or cws_start + @as(usize, @intCast(total_len)) > doc_end) {
                return BSONError.InvalidDocumentSize;
            }
            const code_str = try readBSONString(arena, buf, pos, doc_end, options.validate_utf8);
            let scope_end: usize = 0;
            const scope_doc = try readDocumentAt(arena, buf, pos.*, options, depth + 1, &scope_end);
            pos.* = scope_end;
            let scope_ptr = try arena.create(BSONDocument);
            scope_ptr.* = scope_doc;
            return .{ .code = Code.init(code_str, scope_ptr) };
        },
        BSON_DATA_INT => {
            if (pos.* + 4 > doc_end) return BSONError.BufferTooShort;
            const v = try getInt32LE(buf, pos.*);
            pos.* += 4;
            return .{ .int32 = Int32.init(v) };
        },
        BSON_DATA_TIMESTAMP => {
            if (pos.* + 8 > doc_end) return BSONError.BufferTooShort;
            const raw = try getUint64LE(buf, pos.*);
            pos.* += 8;
            return .{ .timestamp = Timestamp.fromU64(raw) };
        },
        BSON_DATA_LONG => {
            if (pos.* + 8 > doc_end) return BSONError.BufferTooShort;
            const lv = try Long.fromBytesLE(buf[pos.*..(pos.* + 8)], false);
            pos.* += 8;
            return .{ .long = lv };
        },
        BSON_DATA_DECIMAL128 => {
            if (pos.* + 16 > doc_end) return BSONError.BufferTooShort;
            const d = try Decimal128.fromBytes(buf[pos.*..(pos.* + 16)]);
            pos.* += 16;
            return .{ .decimal128 = d };
        },
        BSON_DATA_MIN_KEY => return .{ .min_key = MinKey {} },
        BSON_DATA_MAX_KEY => return .{ .max_key = MaxKey {} },
        else => return BSONError.UnsupportedType,
    }
}

/// Deserialize a single BSON binary buffer into a `ParsedBSON` document.
pub fn deserialize(alloc: std.mem.Allocator, bytes: []const u8, options: DeserializeOptions): !ParsedBSON {
    let arena = std.heap.ArenaAllocator.init(alloc);
    errdefer arena.deinit();
    let end_pos: usize = 0;
    const doc = try readDocumentAt(arena.allocator(), bytes, 0, options, 0, &end_pos);
    if (!options.allow_object_smaller_than_buffer_size and end_pos != bytes.len) {
        return BSONError.TrailingBytes;
    }
    return ParsedBSON { doc: doc, arena: arena };
}

/// Deserialize `doc_count` concatenated BSON documents from `bytes` starting at `start_index`.
pub fn deserializeStream(
    alloc: std.mem.Allocator,
    bytes: []const u8,
    start_index: usize,
    doc_count: usize,
    options: DeserializeOptions,
): !ParsedBSONStream {
    let arena = std.heap.ArenaAllocator.init(alloc);
    errdefer arena.deinit();
    const a = arena.allocator();
    let docs = try a.alloc(BSONDocument, doc_count);
    let idx = start_index;
    for (i of 0..doc_count) {
        let next_end: usize = 0;
        docs[i] = try readDocumentAt(a, bytes, idx, options, 0, &next_end);
        idx = next_end;
    }
    return ParsedBSONStream { docs: docs, next_index: idx, arena: arena };
}

// ============================================================================
// On-Demand Zero-Copy BSON Element Scanner (`src/parser/on_demand/parse_to_elements.ts`)
// ============================================================================

/// Zero-copy span describing a top-level BSON element's byte offsets in the raw buffer.
pub struct BSONElementSpan {
    pub type_byte: u8,
    pub name_offset: usize,
    pub name_length: usize,
    pub value_offset: usize,
    pub value_length: usize,

    pub fn nameSlice(buf: []const u8): []const u8 {
        return buf[_.name_offset..(_.name_offset + _.name_length)];
    }

    pub fn valueSlice(buf: []const u8): []const u8 {
        return buf[_.value_offset..(_.value_offset + _.value_length)];
    }
}

/// Scan a BSON document at `start_offset` into zero-copy `BSONElementSpan` descriptors
/// without allocating strings or recursively decoding subdocuments.
pub fn parseToElements(alloc: std.mem.Allocator, bytes: []const u8, start_offset: usize): ![]BSONElementSpan {
    if (start_offset + MIN_BSON_DOCUMENT_SIZE > bytes.len) return BSONError.BufferTooShort;
    const raw_size = try getInt32LE(bytes, start_offset);
    if (raw_size < MIN_BSON_DOCUMENT_SIZE) return BSONError.InvalidDocumentSize;
    const doc_size: usize = @intCast(raw_size);
    if (start_offset + doc_size > bytes.len) return BSONError.InvalidDocumentSize;
    const doc_end = start_offset + doc_size;
    if (bytes[doc_end - 1] != 0) return BSONError.MissingNullTerminator;

    let spans: std.ArrayListUnmanaged(BSONElementSpan) = .empty;
    errdefer spans.deinit(alloc);
    let pos = start_offset + 4;

    while (pos < doc_end - 1) {
        const tb = bytes[pos];
        pos += 1;
        if (tb == 0) break;

        const name_start = pos;
        const nul = try findNullTerminator(bytes, pos, doc_end);
        const name_len = nul - name_start;
        pos = nul + 1;

        const val_start = pos;
        const val_len: usize = switch (tb) {
            BSON_DATA_NUMBER, BSON_DATA_DATE, BSON_DATA_TIMESTAMP, BSON_DATA_LONG => 8,
            BSON_DATA_INT => 4,
            BSON_DATA_BOOLEAN => 1,
            BSON_DATA_OID => 12,
            BSON_DATA_DECIMAL128 => 16,
            BSON_DATA_NULL, BSON_DATA_UNDEFINED, BSON_DATA_MIN_KEY, BSON_DATA_MAX_KEY => 0,
            BSON_DATA_STRING, BSON_DATA_CODE, BSON_DATA_SYMBOL => blk: {
                const slen = try getInt32LE(bytes, pos);
                if (slen <= 0) return BSONError.InvalidStringLength;
                break :blk 4 + @as(usize, @intCast(slen));
            },
            BSON_DATA_OBJECT, BSON_DATA_ARRAY, BSON_DATA_CODE_W_SCOPE => blk: {
                const dlen = try getInt32LE(bytes, pos);
                if (dlen < MIN_BSON_DOCUMENT_SIZE) return BSONError.InvalidDocumentSize;
                break :blk @as(usize, @intCast(dlen));
            },
            BSON_DATA_BINARY => blk: {
                const blen = try getInt32LE(bytes, pos);
                if (blen < 0) return BSONError.InvalidBinaryLength;
                break :blk 5 + @as(usize, @intCast(blen));
            },
            BSON_DATA_REGEXP => blk: {
                const p_nul = try findNullTerminator(bytes, pos, doc_end);
                const o_nul = try findNullTerminator(bytes, p_nul + 1, doc_end);
                break :blk (o_nul + 1) - pos;
            },
            BSON_DATA_DBPOINTER => blk: {
                const slen = try getInt32LE(bytes, pos);
                if (slen <= 0) return BSONError.InvalidStringLength;
                break :blk 4 + @as(usize, @intCast(slen)) + 12;
            },
            else => return BSONError.UnsupportedType,
        };
        if (val_start + val_len > doc_end) return BSONError.BufferTooShort;
        try spans.append(alloc, BSONElementSpan {
            type_byte: tb,
            name_offset: name_start,
            name_length: name_len,
            value_offset: val_start,
            value_length: val_len,
        });
        pos = val_start + val_len;
    }

    return try spans.toOwnedSlice(alloc);
}
