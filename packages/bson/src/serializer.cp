// BSON 1.1 binary size calculator and serializer.
// Mirrors upstream `src/parser/calculate_size.ts` and `src/parser/serializer.ts`.
const std = @import("std");
import { BSONError } from "./error.cp";
import {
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
    setInt32LE,
    setInt64LE,
    setUint64LE,
    setFloat64LE,
    validateKey,
} from "./byte_utils.cp";
import { BSONDocument, BSONElement, BSONValue } from "./types.cp";

/// Configuration options for BSON serialization.
pub struct SerializeOptions {
    /// Reject keys starting with `$` or containing `.`.
    pub check_keys: bool = false,
    /// Omit elements whose value is `.undefined_val`.
    pub ignore_undefined: bool = true,
    /// Maximum nesting depth before returning `BSONError.SizeExceeded`.
    pub max_depth: usize = 128,

    pub static fn default(): SerializeOptions {
        return .{};
    }
}

fn decimalDigitLen(n: usize): usize {
    if (n < 10) return 1;
    if (n < 100) return 2;
    if (n < 1000) return 3;
    if (n < 10000) return 4;
    if (n < 100000) return 5;
    let v = n;
    let d: usize = 0;
    while (v > 0) { d += 1; v /= 10; }
    return d;
}

/// Calculate exact serialized byte size of a single BSON value (excluding type byte and key CString).
fn calculateValueSize(val: BSONValue, options: SerializeOptions, depth: usize): !usize {
    if (depth > options.max_depth) return BSONError.SizeExceeded;
    return switch (val) {
        .double => 8,
        .string => |s| 4 + s.len + 1,
        .document => |doc| try calculateDocumentSizeDepth(doc, options, depth + 1),
        .array => |items| try calculateArraySizeDepth(items, options, depth + 1),
        .binary => |bin| blk: {
            const payload_len = bin.length();
            if (bin.sub_type == BSON_BINARY_SUBTYPE_BYTE_ARRAY) {
                // Subtype 2 has an extra 4-byte inner length prefix
                break :blk 4 + 1 + 4 + payload_len;
            }
            break :blk 4 + 1 + payload_len;
        },
        .undefined_val, .null_val, .min_key, .max_key => 0,
        .object_id => 12,
        .boolean => 1,
        .datetime => 8,
        .regexp => |re| re.pattern.len + 1 + re.options.len + 1,
        .db_pointer => |dp| 4 + dp.namespace.len + 1 + 12,
        .code => |c| blk: {
            if (sc := c.scope) {
                const scope_size = try calculateDocumentSizeDepth(sc.*, options, depth + 1);
                break :blk 4 + 4 + c.code.len + 1 + scope_size;
            }
            break :blk 4 + c.code.len + 1;
        },
        .symbol => |sym| 4 + sym.value.len + 1,
        .int32 => 4,
        .timestamp => 8,
        .long => 8,
        .decimal128 => 16,
    };
}

fn calculateArraySizeDepth(items: []const BSONValue, options: SerializeOptions, depth: usize): !usize {
    if (depth > options.max_depth) return BSONError.SizeExceeded;
    let total: usize = 4; // int32 total size header
    for (i of 0..items.len) {
        const key_len = decimalDigitLen(i);
        // 1 byte type + key + NUL + value
        const val_sz = try calculateValueSize(items[i], options, depth);
        total += 1 + key_len + 1 + val_sz;
    }
    total += 1; // trailing 0x00
    if (total > MAX_BSON_SIZE) return BSONError.SizeExceeded;
    return total;
}

fn calculateDocumentSizeDepth(doc: BSONDocument, options: SerializeOptions, depth: usize): !usize {
    if (depth > options.max_depth) return BSONError.SizeExceeded;
    let total: usize = 4; // int32 total size header
    for (el of doc.elements) {
        if (options.ignore_undefined and el.val == .undefined_val) continue;
        try validateKey(el.key, options.check_keys);
        const val_sz = try calculateValueSize(el.val, options, depth);
        total += 1 + el.key.len + 1 + val_sz;
    }
    total += 1; // trailing 0x00
    if (total > MAX_BSON_SIZE) return BSONError.SizeExceeded;
    return total;
}

/// Calculate the exact BSON byte length of `doc` under `options`.
pub fn calculateObjectSize(doc: BSONDocument, options: SerializeOptions): !usize {
    return try calculateDocumentSizeDepth(doc, options, 0);
}

fn writeCString(buf: []u8, pos: usize, s: []const u8): !usize {
    if (pos + s.len + 1 > buf.len) return BSONError.OffsetOutOfBounds;
    @memcpy(buf[pos..(pos + s.len)], s);
    buf[pos + s.len] = 0;
    return pos + s.len + 1;
}

fn writeBSONString(buf: []u8, pos: usize, s: []const u8): !usize {
    if (pos + 4 + s.len + 1 > buf.len) return BSONError.OffsetOutOfBounds;
    try setInt32LE(buf, pos, @intCast(s.len + 1));
    @memcpy(buf[(pos + 4)..(pos + 4 + s.len)], s);
    buf[pos + 4 + s.len] = 0;
    return pos + 4 + s.len + 1;
}

fn writeElement(buf: []u8, start_pos: usize, key: []const u8, val: BSONValue, options: SerializeOptions, depth: usize): !usize {
    let pos = start_pos;
    switch (val) {
        .double => |d| {
            buf[pos] = BSON_DATA_NUMBER; pos += 1;
            pos = try writeCString(buf, pos, key);
            try setFloat64LE(buf, pos, d.value);
            return pos + 8;
        },
        .string => |s| {
            buf[pos] = BSON_DATA_STRING; pos += 1;
            pos = try writeCString(buf, pos, key);
            return try writeBSONString(buf, pos, s);
        },
        .document => |doc| {
            buf[pos] = BSON_DATA_OBJECT; pos += 1;
            pos = try writeCString(buf, pos, key);
            return try writeDocumentInto(buf, pos, doc, options, depth + 1);
        },
        .array => |items| {
            buf[pos] = BSON_DATA_ARRAY; pos += 1;
            pos = try writeCString(buf, pos, key);
            return try writeArrayInto(buf, pos, items, options, depth + 1);
        },
        .binary => |bin| {
            buf[pos] = BSON_DATA_BINARY; pos += 1;
            pos = try writeCString(buf, pos, key);
            const payload = bin.value();
            if (bin.sub_type == BSON_BINARY_SUBTYPE_BYTE_ARRAY) {
                try setInt32LE(buf, pos, @intCast(payload.len + 4));
                pos += 4;
                buf[pos] = bin.sub_type; pos += 1;
                try setInt32LE(buf, pos, @intCast(payload.len));
                pos += 4;
            } else {
                try setInt32LE(buf, pos, @intCast(payload.len));
                pos += 4;
                buf[pos] = bin.sub_type; pos += 1;
            }
            @memcpy(buf[pos..(pos + payload.len)], payload);
            return pos + payload.len;
        },
        .undefined_val => {
            buf[pos] = BSON_DATA_UNDEFINED; pos += 1;
            return try writeCString(buf, pos, key);
        },
        .object_id => |oid| {
            buf[pos] = BSON_DATA_OID; pos += 1;
            pos = try writeCString(buf, pos, key);
            @memcpy(buf[pos..(pos + 12)], &oid.id);
            return pos + 12;
        },
        .boolean => |b| {
            buf[pos] = BSON_DATA_BOOLEAN; pos += 1;
            pos = try writeCString(buf, pos, key);
            buf[pos] = if (b) 1 else 0;
            return pos + 1;
        },
        .datetime => |ms| {
            buf[pos] = BSON_DATA_DATE; pos += 1;
            pos = try writeCString(buf, pos, key);
            try setInt64LE(buf, pos, ms);
            return pos + 8;
        },
        .null_val => {
            buf[pos] = BSON_DATA_NULL; pos += 1;
            return try writeCString(buf, pos, key);
        },
        .regexp => |re| {
            if (std.mem.indexOfScalar(u8, re.pattern, 0) != null or std.mem.indexOfScalar(u8, re.options, 0) != null) {
                return BSONError.InvalidRegExp;
            }
            buf[pos] = BSON_DATA_REGEXP; pos += 1;
            pos = try writeCString(buf, pos, key);
            pos = try writeCString(buf, pos, re.pattern);
            return try writeCString(buf, pos, re.options);
        },
        .db_pointer => |dp| {
            buf[pos] = BSON_DATA_DBPOINTER; pos += 1;
            pos = try writeCString(buf, pos, key);
            pos = try writeBSONString(buf, pos, dp.namespace);
            @memcpy(buf[pos..(pos + 12)], &dp.oid.id);
            return pos + 12;
        },
        .code => |c| {
            if (sc := c.scope) {
                buf[pos] = BSON_DATA_CODE_W_SCOPE; pos += 1;
                pos = try writeCString(buf, pos, key);
                const size_pos = pos;
                pos += 4;
                pos = try writeBSONString(buf, pos, c.code);
                pos = try writeDocumentInto(buf, pos, sc.*, options, depth + 1);
                try setInt32LE(buf, size_pos, @intCast(pos - size_pos));
                return pos;
            }
            buf[pos] = BSON_DATA_CODE; pos += 1;
            pos = try writeCString(buf, pos, key);
            return try writeBSONString(buf, pos, c.code);
        },
        .symbol => |sym| {
            buf[pos] = BSON_DATA_SYMBOL; pos += 1;
            pos = try writeCString(buf, pos, key);
            return try writeBSONString(buf, pos, sym.value);
        },
        .int32 => |i32v| {
            buf[pos] = BSON_DATA_INT; pos += 1;
            pos = try writeCString(buf, pos, key);
            try setInt32LE(buf, pos, i32v.value);
            return pos + 4;
        },
        .timestamp => |ts| {
            buf[pos] = BSON_DATA_TIMESTAMP; pos += 1;
            pos = try writeCString(buf, pos, key);
            try setUint64LE(buf, pos, ts.toU64());
            return pos + 8;
        },
        .long => |lv| {
            buf[pos] = BSON_DATA_LONG; pos += 1;
            pos = try writeCString(buf, pos, key);
            const raw = lv.toBytesLE();
            @memcpy(buf[pos..(pos + 8)], &raw);
            return pos + 8;
        },
        .decimal128 => |d128| {
            buf[pos] = BSON_DATA_DECIMAL128; pos += 1;
            pos = try writeCString(buf, pos, key);
            @memcpy(buf[pos..(pos + 16)], &d128.bytes);
            return pos + 16;
        },
        .min_key => {
            buf[pos] = BSON_DATA_MIN_KEY; pos += 1;
            return try writeCString(buf, pos, key);
        },
        .max_key => {
            buf[pos] = BSON_DATA_MAX_KEY; pos += 1;
            return try writeCString(buf, pos, key);
        },
    }
}

fn writeArrayInto(buf: []u8, start_pos: usize, items: []const BSONValue, options: SerializeOptions, depth: usize): !usize {
    if (depth > options.max_depth) return BSONError.SizeExceeded;
    let pos = start_pos + 4;
    let key_buf: [24]u8 = undefined;
    for (i of 0..items.len) {
        const key = std.fmt.bufPrint(&key_buf, "{d}", .{ i }) catch unreachable;
        pos = try writeElement(buf, pos, key, items[i], options, depth);
    }
    buf[pos] = 0;
    pos += 1;
    try setInt32LE(buf, start_pos, @intCast(pos - start_pos));
    return pos;
}

fn writeDocumentInto(buf: []u8, start_pos: usize, doc: BSONDocument, options: SerializeOptions, depth: usize): !usize {
    if (depth > options.max_depth) return BSONError.SizeExceeded;
    let pos = start_pos + 4;
    for (el of doc.elements) {
        if (options.ignore_undefined and el.val == .undefined_val) continue;
        try validateKey(el.key, options.check_keys);
        pos = try writeElement(buf, pos, el.key, el.val, options, depth);
    }
    buf[pos] = 0;
    pos += 1;
    try setInt32LE(buf, start_pos, @intCast(pos - start_pos));
    return pos;
}

/// Serialize `doc` into a newly allocated BSON byte slice (caller frees).
pub fn serialize(alloc: std.mem.Allocator, doc: BSONDocument, options: SerializeOptions): ![]u8 {
    const size = try calculateObjectSize(doc, options);
    let buf = try unsafe { alloc.alloc(u8, size) };
    errdefer { unsafe { alloc.free(buf); } }
    const end_pos = try writeDocumentInto(buf, 0, doc, options, 0);
    if (end_pos != size) return BSONError.InvalidDocumentSize;
    return buf;
}

/// Serialize `doc` directly into caller-provided `buf` starting at `start_index`,
/// returning the new end byte index (mirrors `serializeWithBufferAndIndex`).
pub fn serializeWithBufferAndIndex(
    doc: BSONDocument,
    buf: []u8,
    start_index: usize,
    options: SerializeOptions,
): !usize {
    const size = try calculateObjectSize(doc, options);
    if (start_index + size > buf.len) return BSONError.OffsetOutOfBounds;
    return try writeDocumentInto(buf, start_index, doc, options, 0);
}
