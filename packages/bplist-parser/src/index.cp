// Source: npm/bplist-parser@0.7.0 (https://github.com/joeferner/node-bplist-parser, MIT) | Upstream LOC: 398 -> CP LOC: 609 (153.0%)
//
// Apple Binary Property List (`bplist00`) binary decoder ported 1:1 from `bplist-parser`.
// Supports the full bplist00 format:
// - 8-byte `bplist00` header & 32-byte trailer validation
// - Offset table decoding (1..8 byte offsets)
// - All object markers: null/fill (0x0), bool (0x08/0x09), int (0x1, 1/2/4/8/16 bytes),
//   real (0x2, float32/float64 BE), date (0x3, Apple Core Data epoch 2001-01-01),
//   data (0x4), ASCII string (0x5), UTF-16BE string (0x6 -> UTF-8), UID (0x8),
//   array (0xA), and dictionary (0xD)
// - Extended length encoding (`objInfo == 0xF`)
// - Circular reference detection, `maxObjectSize`, `maxObjectCount`, `maxExpandedObjectCount`

const std = @import("std");

/// Apple Core Data epoch offset in milliseconds since Unix epoch (2001-01-01T00:00:00Z).
pub const EPOCH: i64 = 978307200000;

/// Default maximum byte size of a single data/string/container object (100 MB).
pub const DEFAULT_MAX_OBJECT_SIZE: usize = 100 * 1000 * 1000;

/// Default maximum number of objects in the offset table (32,768).
pub const DEFAULT_MAX_OBJECT_COUNT: usize = 32768;

/// Default maximum number of expanded object visits (1,000,000).
pub const DEFAULT_MAX_EXPANDED_OBJECT_COUNT: usize = 1000000;

/// Module-level mutable parser limits matching upstream `bplist-parser` exports.
pub let debug: bool = false;
pub let maxObjectSize: usize = DEFAULT_MAX_OBJECT_SIZE;
pub let maxObjectCount: usize = DEFAULT_MAX_OBJECT_COUNT;
pub let maxExpandedObjectCount: usize = DEFAULT_MAX_EXPANDED_OBJECT_COUNT;

/// Configure `maxObjectSize` globally.
pub fn setMaxObjectSize(value: usize) {
    maxObjectSize = value;
}

/// Configure `maxObjectCount` globally.
pub fn setMaxObjectCount(value: usize) {
    maxObjectCount = value;
}

/// Configure `maxExpandedObjectCount` globally.
pub fn setMaxExpandedObjectCount(value: usize) {
    maxExpandedObjectCount = value;
}

/// Per-call parser configuration (allows isolated limit overrides without global state).
pub struct ParserConfig {
    pub max_object_size: usize = DEFAULT_MAX_OBJECT_SIZE,
    pub max_object_count: usize = DEFAULT_MAX_OBJECT_COUNT,
    pub max_expanded_object_count: usize = DEFAULT_MAX_EXPANDED_OBJECT_COUNT,

    pub static fn init() -> ParserConfig {
        return ParserConfig {
            max_object_size: maxObjectSize,
            max_object_count: maxObjectCount,
            max_expanded_object_count: maxExpandedObjectCount,
        };
    }
}

/// Binary plist UID wrapper (mirrors upstream `class UID { UID; constructor(id) }`).
pub struct UID {
    pub id: u64 = 0,

    pub static fn init(id: u64) -> UID {
        return UID { id: id };
    }
}

/// Parsed 32-byte bplist00 trailer.
pub struct Trailer {
    pub offset_size: u8,
    pub object_ref_size: u8,
    pub num_objects: u64,
    pub top_object: u64,
    pub offset_table_offset: u64,
}

/// Key-value pair inside a `PlistValue.Dict`.
pub struct DictEntry {
    pub key: []u8,
    pub value: PlistValue,
}

/// Decoded Apple Binary Property List value.
pub union(enum) PlistValue {
    Null,
    Bool: bool,
    Int: i128,
    Real: f64,
    /// Milliseconds since Unix epoch (`EPOCH + 1000.0 * seconds`).
    Date: f64,
    /// Owned raw byte slice copied from the binary plist data object.
    Data: []u8,
    /// Owned UTF-8 string (decoded from ASCII or UTF-16BE).
    String: []u8,
    Uid: UID,
    Array: []PlistValue,
    Dict: []DictEntry,

    /// Look up a key in a `PlistValue.Dict`. Returns `null` if not a dict or key not found.
    pub fn dictGet(key: []const u8) -> PlistValue? {
        switch (_) {
            PlistValue.Dict => |entries| {
                let i: usize = 0;
                while (i < entries.len) {
                    if (std.mem.eql(u8, entries[i].key, key)) {
                        return entries[i].value;
                    }
                    i += 1;
                }
                return null;
            },
            else => return null,
        }
    }

    /// Recursively free all memory owned by this `PlistValue`.
    pub fn deinit(allocator: std.mem.Allocator) {
        switch (_) {
            PlistValue.Data => |buf| {
                allocator.free(buf);
            },
            PlistValue.String => |s| {
                allocator.free(s);
            },
            PlistValue.Array => |items| {
                let i: usize = 0;
                while (i < items.len) {
                    let elem = items[i];
                    elem.deinit(allocator);
                    i += 1;
                }
                allocator.free(items);
            },
            PlistValue.Dict => |entries| {
                let i: usize = 0;
                while (i < entries.len) {
                    allocator.free(entries[i].key);
                    let val = entries[i].value;
                    val.deinit(allocator);
                    i += 1;
                }
                allocator.free(entries);
            },
            else => {},
        }
    }
}

/// Read an unsigned big-endian integer from `bytes` (1..8 bytes).
pub fn readUInt(bytes: []const u8) -> u64 {
    let val: u64 = 0;
    let i: usize = 0;
    while (i < bytes.len) {
        val = (val << 8) | @as(u64, bytes[i]);
        i += 1;
    }
    return val;
}

/// Read an unsigned big-endian 128-bit integer from `bytes` (1..16 bytes).
pub fn readBigUInt(bytes: []const u8) -> u128 {
    let val: u128 = 0;
    let i: usize = 0;
    while (i < bytes.len) {
        val = (val << 8) | @as(u128, bytes[i]);
        i += 1;
    }
    return val;
}

/// Read a bplist integer (1, 2, 4, 8, or 16 bytes big-endian).
/// Per Apple bplist00 specification and upstream `readInteger`, 8-byte integers are signed two's complement.
pub fn readInteger(bytes: []const u8) -> i128 {
    const unsigned_val = readBigUInt(bytes);
    if (bytes.len == 8 && (bytes[0] & 0x80) != 0) {
        const signed64: i64 = @bitCast(@as(u64, @intCast(unsigned_val)));
        return @as(i128, signed64);
    }
    return @as(i128, @intCast(unsigned_val));
}

/// Read an unsigned 64-bit big-endian integer starting at `buffer[start..start+8]`.
pub fn readUInt64BE(buffer: []const u8, start: usize) -> u64 {
    return readUInt(buffer[start..(start + 8)]);
}

/// Read a 32-bit IEEE 754 big-endian float.
pub fn readFloat32BE(bytes: []const u8) -> f64 {
    const bits: u32 = (@as(u32, bytes[0]) << 24) |
        (@as(u32, bytes[1]) << 16) |
        (@as(u32, bytes[2]) << 8) |
        @as(u32, bytes[3]);
    const f: f32 = @bitCast(bits);
    return @as(f64, f);
}

/// Read a 64-bit IEEE 754 big-endian double.
pub fn readFloat64BE(bytes: []const u8) -> f64 {
    const bits: u64 = readUInt(bytes[0..8]);
    const f: f64 = @bitCast(bits);
    return f;
}

/// Swap adjacent byte pairs in-place (mirrors upstream `swapBytes` for UTF-16BE <-> UTF-16LE).
pub fn swapBytes(buf: []u8) {
    let i: usize = 0;
    while (i + 1 < buf.len) {
        const a = buf[i];
        buf[i] = buf[i + 1];
        buf[i + 1] = a;
        i += 2;
    }
}

/// Decode a UTF-16BE byte slice into an owned UTF-8 byte slice.
pub fn utf16BeToUtf8(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 {
    if ((bytes.len & 1) != 0) {
        return error.InvalidUtf16;
    }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < bytes.len) {
        const unit1: u16 = (@as(u16, bytes[i]) << 8) | @as(u16, bytes[i + 1]);
        i += 2;
        let cp: u21 = 0;
        if (unit1 >= 0xD800 && unit1 <= 0xDBFF) {
            if (i + 1 < bytes.len) {
                const unit2: u16 = (@as(u16, bytes[i]) << 8) | @as(u16, bytes[i + 1]);
                if (unit2 >= 0xDC00 && unit2 <= 0xDFFF) {
                    i += 2;
                    const hi: u32 = @as(u32, unit1 - 0xD800);
                    const lo: u32 = @as(u32, unit2 - 0xDC00);
                    cp = @as(u21, @intCast(0x10000 + ((hi << 10) | lo)));
                } else {
                    cp = 0xFFFD;
                }
            } else {
                cp = 0xFFFD;
            }
        } else if (unit1 >= 0xDC00 && unit1 <= 0xDFFF) {
            cp = 0xFFFD;
        } else {
            cp = @as(u21, unit1);
        }
        let utf8_buf: [4]u8 = [0; 4];
        const n = std.unicode.utf8Encode(cp, &utf8_buf) catch 0;
        if (n > 0) {
            try out.appendSlice(allocator, utf8_buf[0..n]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Parse and validate the 8-byte header and 32-byte trailer of a binary plist buffer.
pub fn parseTrailer(buffer: []const u8, config: ParserConfig) -> !Trailer {
    if (buffer.len < 8 || !std.mem.eql(u8, buffer[0..8], "bplist00")) {
        return error.InvalidHeader;
    }
    if (buffer.len < 40) {
        return error.MissingTrailer;
    }
    const trailer = buffer[(buffer.len - 32)..buffer.len];
    const offset_size = trailer[6];
    if (offset_size < 1 || offset_size > 8) {
        return error.InvalidOffsetSize;
    }
    const object_ref_size = trailer[7];
    if (object_ref_size < 1 || object_ref_size > 8) {
        return error.InvalidObjectRefSize;
    }
    const num_objects = readUInt64BE(trailer, 8);
    if (num_objects == 0) {
        return error.ZeroObjectCount;
    }
    if (num_objects > @as(u64, config.max_object_count)) {
        return error.MaxObjectCountExceeded;
    }
    const top_object = readUInt64BE(trailer, 16);
    if (top_object >= num_objects) {
        return error.InvalidTopObject;
    }
    const offset_table_offset = readUInt64BE(trailer, 24);
    const offset_table_size: u128 = @as(u128, num_objects) * @as(u128, offset_size);
    const object_data_end: u128 = @as(u128, buffer.len - 32);
    if (offset_table_offset < 8 || (@as(u128, offset_table_offset) + offset_table_size) > object_data_end) {
        return error.InvalidOffsetTable;
    }
    return Trailer {
        offset_size: offset_size,
        object_ref_size: object_ref_size,
        num_objects: num_objects,
        top_object: top_object,
        offset_table_offset: offset_table_offset,
    };
}

/// Internal recursive parser state for a single `parseBuffer` invocation.
struct ParseContext {
    allocator: std.mem.Allocator,
    buffer: []const u8,
    config: ParserConfig,
    offset_table: []usize,
    offset_table_offset: usize,
    object_ref_size: usize,
    expanded_object_count: usize,
    objects_being_parsed: []bool,

    fn readObjectBytes(start: usize, length: usize) -> ![]const u8 {
        if (start < 8 || start > _.offset_table_offset || length > (_.offset_table_offset - start)) {
            return error.OutOfBounds;
        }
        return _.buffer[start..(start + length)];
    }

    fn readLengthAndOffset(offset: usize, obj_info: u8) -> !struct { length: u64, data_offset: usize } {
        if (obj_info != 0x0F) {
            return .{ length: @as(u64, obj_info), data_offset: 1 };
        }
        const marker_bytes = try _.readObjectBytes(offset + 1, 1);
        const int_type_byte = marker_bytes[0];
        const int_type = (int_type_byte & 0xF0) >> 4;
        if (int_type != 1) {
            return error.InvalidLengthMarkerType;
        }
        const int_info = int_type_byte & 0x0F;
        if (int_info > 3) {
            return error.UnsupportedLengthWidth;
        }
        const int_length: usize = @as(usize, 1) << @as(u6, @intCast(int_info));
        const len_bytes = try _.readObjectBytes(offset + 2, int_length);
        const len_val = readUInt(len_bytes);
        return .{ length: len_val, data_offset: 2 + int_length };
    }

    fn parseObject(*_, table_offset: usize) -> !PlistValue {
        if (table_offset >= _.offset_table.len) {
            return error.InvalidObjectRef;
        }
        _.expanded_object_count += 1;
        if (_.expanded_object_count > _.config.max_expanded_object_count) {
            return error.MaxExpandedObjectCountExceeded;
        }
        if (_.objects_being_parsed[table_offset]) {
            return error.CircularReference;
        }
        _.objects_being_parsed[table_offset] = true;
        defer _.objects_being_parsed[table_offset] = false;
        return try _.parseObjectAt(table_offset);
    }

    fn parseObjectAt(*_, table_offset: usize) -> !PlistValue {
        const offset = _.offset_table[table_offset];
        if (offset < 8 || offset >= _.offset_table_offset || offset >= _.buffer.len) {
            return error.InvalidObjectOffset;
        }
        const marker = _.buffer[offset];
        const obj_type = (marker & 0xF0) >> 4;
        const obj_info = marker & 0x0F;

        if (obj_type == 0x0) {
            // Simple: null (0x0), false (0x8), true (0x9), fill (0xF)
            if (obj_info == 0x0 || obj_info == 0xF) {
                return PlistValue.Null;
            }
            if (obj_info == 0x8) {
                return PlistValue { Bool: false };
            }
            if (obj_info == 0x9) {
                return PlistValue { Bool: true };
            }
            return error.UnhandledSimpleType;
        }
        if (obj_type == 0x1) {
            // Integer: 2^obj_info bytes (max 16 bytes)
            if (obj_info > 4) {
                return error.UnsupportedIntegerLength;
            }
            const length: usize = @as(usize, 1) << @as(u6, @intCast(obj_info));
            const int_bytes = try _.readObjectBytes(offset + 1, length);
            return PlistValue { Int: readInteger(int_bytes) };
        }
        if (obj_type == 0x2) {
            // Real: 4-byte float32 or 8-byte float64 BE
            if (obj_info > 3) {
                return error.UnsupportedRealLength;
            }
            const length: usize = @as(usize, 1) << @as(u6, @intCast(obj_info));
            const real_bytes = try _.readObjectBytes(offset + 1, length);
            if (length == 4) {
                return PlistValue { Real: readFloat32BE(real_bytes) };
            }
            if (length == 8) {
                return PlistValue { Real: readFloat64BE(real_bytes) };
            }
            return error.UnsupportedRealLength;
        }
        if (obj_type == 0x3) {
            // Date: obj_info must be 3 (8-byte float64 BE seconds since 2001-01-01)
            if (obj_info != 3) {
                return error.UnsupportedDateMarker;
            }
            const date_bytes = try _.readObjectBytes(offset + 1, 8);
            const secs = readFloat64BE(date_bytes);
            return PlistValue { Date: @as(f64, @floatFromInt(EPOCH)) + 1000.0 * secs };
        }
        if (obj_type == 0x4) {
            // Data: raw bytes
            const info = try _.readLengthAndOffset(offset, obj_info);
            if (info.length > @as(u64, _.config.max_object_size)) {
                return error.MaxObjectSizeExceeded;
            }
            const slice = try _.readObjectBytes(offset + info.data_offset, @as(usize, @intCast(info.length)));
            const copy = try _.allocator.dupe(u8, slice);
            return PlistValue { Data: copy };
        }
        if (obj_type == 0x5) {
            // ASCII string
            const info = try _.readLengthAndOffset(offset, obj_info);
            if (info.length > @as(u64, _.config.max_object_size)) {
                return error.MaxObjectSizeExceeded;
            }
            const slice = try _.readObjectBytes(offset + info.data_offset, @as(usize, @intCast(info.length)));
            const copy = try _.allocator.dupe(u8, slice);
            return PlistValue { String: copy };
        }
        if (obj_type == 0x6) {
            // UTF-16BE string
            const info = try _.readLengthAndOffset(offset, obj_info);
            const byte_len: u128 = @as(u128, info.length) * 2;
            if (byte_len > @as(u128, _.config.max_object_size)) {
                return error.MaxObjectSizeExceeded;
            }
            const slice = try _.readObjectBytes(offset + info.data_offset, @as(usize, @intCast(byte_len)));
            const utf8 = try utf16BeToUtf8(_.allocator, slice);
            return PlistValue { String: utf8 };
        }
        if (obj_type == 0x8) {
            // UID: obj_info + 1 bytes (1..8)
            const length: usize = @as(usize, obj_info) + 1;
            if (length > 8) {
                return error.UnsupportedUidLength;
            }
            const uid_bytes = try _.readObjectBytes(offset + 1, length);
            return PlistValue { Uid: UID.init(readUInt(uid_bytes)) };
        }
        if (obj_type == 0xA) {
            // Array
            const info = try _.readLengthAndOffset(offset, obj_info);
            const refs_size: u128 = @as(u128, info.length) * @as(u128, _.object_ref_size);
            if (refs_size > @as(u128, _.config.max_object_size)) {
                return error.MaxObjectSizeExceeded;
            }
            const count: usize = @as(usize, @intCast(info.length));
            const refs = try _.readObjectBytes(offset + info.data_offset, @as(usize, @intCast(refs_size)));
            let items = try _.allocator.alloc(PlistValue, count);
            let filled: usize = 0;
            errdefer {
                let k: usize = 0;
                while (k < filled) {
                    items[k].deinit(_.allocator);
                    k += 1;
                }
                _.allocator.free(items);
            }
            let i: usize = 0;
            while (i < count) {
                const ref_start = i * _.object_ref_size;
                const obj_ref: usize = @intCast(readUInt(refs[ref_start..(ref_start + _.object_ref_size)]));
                items[i] = try _.parseObject(obj_ref);
                filled += 1;
                i += 1;
            }
            return PlistValue { Array: items };
        }
        if (obj_type == 0xD) {
            // Dictionary: `count` key refs followed by `count` value refs
            const info = try _.readLengthAndOffset(offset, obj_info);
            const refs_size: u128 = @as(u128, info.length) * 2 * @as(u128, _.object_ref_size);
            if (refs_size > @as(u128, _.config.max_object_size)) {
                return error.MaxObjectSizeExceeded;
            }
            const count: usize = @as(usize, @intCast(info.length));
            const refs = try _.readObjectBytes(offset + info.data_offset, @as(usize, @intCast(refs_size)));
            let entries = try _.allocator.alloc(DictEntry, count);
            let filled: usize = 0;
            errdefer {
                let k: usize = 0;
                while (k < filled) {
                    _.allocator.free(entries[k].key);
                    entries[k].value.deinit(_.allocator);
                    k += 1;
                }
                _.allocator.free(entries);
            }
            let i: usize = 0;
            while (i < count) {
                const key_start = i * _.object_ref_size;
                const val_start = (count + i) * _.object_ref_size;
                const key_ref: usize = @intCast(readUInt(refs[key_start..(key_start + _.object_ref_size)]));
                const val_ref: usize = @intCast(readUInt(refs[val_start..(val_start + _.object_ref_size)]));
                let key_obj = try _.parseObject(key_ref);
                const key_str = try plistValueToKeyString(_.allocator, &key_obj);
                errdefer _.allocator.free(key_str);
                const val_obj = try _.parseObject(val_ref);
                entries[i] = DictEntry { key: key_str, value: val_obj };
                filled += 1;
                i += 1;
            }
            return PlistValue { Dict: entries };
        }
        return error.UnhandledType;
    }
}

/// Convert a parsed dictionary key `PlistValue` to an owned UTF-8 key string (consuming `key_obj`).
fn plistValueToKeyString(allocator: std.mem.Allocator, key_obj: *PlistValue) -> ![]u8 {
    switch (key_obj.*) {
        PlistValue.String => |s| {
            return s;
        },
        PlistValue.Int => |n| {
            return try std.fmt.allocPrint(allocator, "{d}", .{n});
        },
        PlistValue.Bool => |b| {
            return try allocator.dupe(u8, if (b) "true" else "false");
        },
        PlistValue.Null => {
            return try allocator.dupe(u8, "null");
        },
        PlistValue.Uid => |u| {
            return try std.fmt.allocPrint(allocator, "UID({d})", .{u.id});
        },
        else => {
            key_obj.deinit(allocator);
            return try allocator.dupe(u8, "");
        },
    }
}

/// Parse a `bplist00` binary buffer with explicit `ParserConfig`.
/// Caller owns the returned `PlistValue` and must call `.deinit(allocator)`.
pub fn parseBufferWithConfig(allocator: std.mem.Allocator, buffer: []const u8, config: ParserConfig) -> !PlistValue {
    const trailer = try parseTrailer(buffer, config);
    const num_objects: usize = @intCast(trailer.num_objects);
    const offset_size: usize = @intCast(trailer.offset_size);
    const offset_table_offset: usize = @intCast(trailer.offset_table_offset);

    let offset_table = try allocator.alloc(usize, num_objects);
    defer allocator.free(offset_table);

    let i: usize = 0;
    while (i < num_objects) {
        const start = offset_table_offset + i * offset_size;
        const obj_offset = readUInt(buffer[start..(start + offset_size)]);
        if (obj_offset < 8 || obj_offset >= trailer.offset_table_offset) {
            return error.InvalidObjectOffset;
        }
        offset_table[i] = @intCast(obj_offset);
        i += 1;
    }

    let objects_being_parsed = try allocator.alloc(bool, num_objects);
    defer allocator.free(objects_being_parsed);
    let j: usize = 0;
    while (j < num_objects) {
        objects_being_parsed[j] = false;
        j += 1;
    }

    let ctx = ParseContext {
        allocator: allocator,
        buffer: buffer,
        config: config,
        offset_table: offset_table,
        offset_table_offset: offset_table_offset,
        object_ref_size: @intCast(trailer.object_ref_size),
        expanded_object_count: 0,
        objects_being_parsed: objects_being_parsed,
    };

    return try ctx.parseObject(@as(usize, @intCast(trailer.top_object)));
}

/// Parse a `bplist00` binary buffer using current global limits (mirrors upstream `parseBuffer`).
pub fn parseBuffer(allocator: std.mem.Allocator, buffer: []const u8) -> !PlistValue {
    return try parseBufferWithConfig(allocator, buffer, ParserConfig.init());
}

/// Parse a `bplist00` binary buffer and wrap the root object in a 1-element slice
/// matching upstream `parseBuffer(buffer)` returning `[parseObject(topObject)]`.
pub fn parseBufferList(allocator: std.mem.Allocator, buffer: []const u8) -> ![]PlistValue {
    const root = try parseBuffer(allocator, buffer);
    let list = try allocator.alloc(PlistValue, 1);
    list[0] = root;
    return list;
}

/// Synchronously read and parse a `bplist00` file from disk (mirrors upstream `parseFileSync`).
pub fn parseFileSync(allocator: std.mem.Allocator, file_path: []const u8) -> !PlistValue {
    const data = try std.fs.cwd().readFileAlloc(allocator, file_path, maxObjectSize);
    defer allocator.free(data);
    return try parseBuffer(allocator, data);
}
