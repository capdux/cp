// Source: npm/bplist-parser@0.7.0 (https://github.com/joeferner/node-bplist-parser, MIT) | Upstream LOC: 398 -> CP LOC: 397 (99.7%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const EPOCH: i64 = 978307200000;
pub const DEFAULT_MAX_OBJECT_SIZE: usize = 100 * 1000 * 1000;
pub const DEFAULT_MAX_OBJECT_COUNT: usize = 32768;
pub const DEFAULT_MAX_EXPANDED_OBJECT_COUNT: usize = 1000000;

pub let debug: bool = false;
pub let maxObjectSize: usize = DEFAULT_MAX_OBJECT_SIZE;
pub let maxObjectCount: usize = DEFAULT_MAX_OBJECT_COUNT;
pub let maxExpandedObjectCount: usize = DEFAULT_MAX_EXPANDED_OBJECT_COUNT;

pub fn setMaxObjectSize(value: usize) { maxObjectSize = value; }
pub fn setMaxObjectCount(value: usize) { maxObjectCount = value; }
pub fn setMaxExpandedObjectCount(value: usize) { maxExpandedObjectCount = value; }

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

pub struct UID {
    pub id: u64 = 0,
    pub static fn init(id: u64) -> UID { return UID { id: id }; }
}

pub struct Trailer {
    pub offset_size: u8,
    pub object_ref_size: u8,
    pub num_objects: u64,
    pub top_object: u64,
    pub offset_table_offset: u64,
}

pub struct DictEntry {
    pub key: []u8,
    pub value: PlistValue,
}

pub union(enum) PlistValue {
    Null,
    Bool: bool,
    Int: i128,
    Real: f64,
    Date: f64,
    Data: []u8,
    String: []u8,
    Uid: UID,
    Array: []PlistValue,
    Dict: []DictEntry,

    pub fn dictGet(key: []const u8) -> PlistValue? {
        switch (_) {
            PlistValue.Dict => |entries| {
                for (e of entries) {
                    if (std.mem.eql(u8, e.key, key)) return e.value;
                }
                return null;
            },
            else => return null,
        }
    }

    pub fn deinit(allocator: std.mem.Allocator) {
        switch (_) {
            PlistValue.Data => |buf| unsafe { allocator.free(buf) },
            PlistValue.String => |s| unsafe { allocator.free(s) },
            PlistValue.Array => |items| {
                for (item of items) {
                    let elem = item;
                    elem.deinit(allocator);
                }
                unsafe { allocator.free(items); }
            },
            PlistValue.Dict => |entries| {
                for (e of entries) {
                    unsafe { allocator.free(e.key); }
                    let val = e.value;
                    val.deinit(allocator);
                }
                unsafe { allocator.free(entries); }
            },
            else => {},
        }
    }
}

pub fn readUInt(bytes: []const u8) -> u64 {
    let val: u64 = 0;
    for (b of bytes) val = (val << 8) | @as(u64, b);
    return val;
}

pub fn readBigUInt(bytes: []const u8) -> u128 {
    let val: u128 = 0;
    for (b of bytes) val = (val << 8) | @as(u128, b);
    return val;
}

pub fn readInteger(bytes: []const u8) -> i128 {
    const unsigned_val = readBigUInt(bytes);
    if (bytes.len == 8 && (bytes[0] & 0x80) != 0) {
        const signed64: i64 = @bitCast(@as(u64, @intCast(unsigned_val)));
        return @as(i128, signed64);
    }
    return @as(i128, @intCast(unsigned_val));
}

pub fn readUInt64BE(buffer: []const u8, start: usize) -> u64 {
    return readUInt(buffer[start..(start + 8)]);
}

pub fn readFloat32BE(bytes: []const u8) -> f64 {
    const f: f32 = @bitCast(@as(u32, @intCast(readUInt(bytes[0..4]))));
    return @as(f64, f);
}

pub fn readFloat64BE(bytes: []const u8) -> f64 {
    return @bitCast(readUInt(bytes[0..8]));
}

pub fn swapBytes(buf: []u8) {
    let i: usize = 0;
    while (i + 1 < buf.len) : (i += 2) {
        const a = buf[i];
        buf[i] = buf[i + 1];
        buf[i + 1] = a;
    }
}

pub fn utf16BeToUtf8(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 {
    if ((bytes.len & 1) != 0) return error.InvalidUtf16;
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < bytes.len) {
        const unit1: u16 = (@as(u16, bytes[i]) << 8) | @as(u16, bytes[i + 1]);
        i += 2;
        let cp: u21 = 0xFFFD;
        if (unit1 >= 0xD800 && unit1 <= 0xDBFF) {
            if (i + 1 < bytes.len) {
                const unit2: u16 = (@as(u16, bytes[i]) << 8) | @as(u16, bytes[i + 1]);
                if (unit2 >= 0xDC00 && unit2 <= 0xDFFF) {
                    i += 2;
                    cp = @as(u21, @intCast(0x10000 + ((@as(u32, unit1 - 0xD800) << 10) | @as(u32, unit2 - 0xDC00))));
                }
            }
        } else if (unit1 < 0xDC00 || unit1 > 0xDFFF) {
            cp = @as(u21, unit1);
        }
        let utf8_buf: [4]u8 = [0; 4];
        const n = std.unicode.utf8Encode(cp, &utf8_buf) catch 0;
        if (n > 0) try out.appendSlice(utf8_buf[0..n]);
    }
    return try out.toOwnedSlice();
}

pub fn parseTrailer(buffer: []const u8, config: ParserConfig) -> !Trailer {
    if (buffer.len < 8 || !std.mem.eql(u8, buffer[0..8], "bplist00")) return error.InvalidHeader;
    if (buffer.len < 40) return error.MissingTrailer;
    const trailer = buffer[(buffer.len - 32)..buffer.len];
    const offset_size = trailer[6];
    if (offset_size < 1 || offset_size > 8) return error.InvalidOffsetSize;
    const object_ref_size = trailer[7];
    if (object_ref_size < 1 || object_ref_size > 8) return error.InvalidObjectRefSize;
    const num_objects = readUInt64BE(trailer, 8);
    if (num_objects == 0) return error.ZeroObjectCount;
    if (num_objects > @as(u64, config.max_object_count)) return error.MaxObjectCountExceeded;
    const top_object = readUInt64BE(trailer, 16);
    if (top_object >= num_objects) return error.InvalidTopObject;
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
        if (obj_info != 0x0F) return .{ length: @as(u64, obj_info), data_offset: 1 };
        const int_type_byte = (try _.readObjectBytes(offset + 1, 1))[0];
        if (((int_type_byte & 0xF0) >> 4) != 1) return error.InvalidLengthMarkerType;
        const int_info = int_type_byte & 0x0F;
        if (int_info > 3) return error.UnsupportedLengthWidth;
        const int_length: usize = @as(usize, 1) << @as(u6, @intCast(int_info));
        const len_bytes = try _.readObjectBytes(offset + 2, int_length);
        return .{ length: readUInt(len_bytes), data_offset: 2 + int_length };
    }

    fn parseObject(*_, table_offset: usize) -> !PlistValue {
        if (table_offset >= _.offset_table.len) return error.InvalidObjectRef;
        _.expanded_object_count += 1;
        if (_.expanded_object_count > _.config.max_expanded_object_count) return error.MaxExpandedObjectCountExceeded;
        if (_.objects_being_parsed[table_offset]) return error.CircularReference;
        _.objects_being_parsed[table_offset] = true;
        defer _.objects_being_parsed[table_offset] = false;
        return try _.parseObjectAt(table_offset);
    }

    fn parseObjectAt(*_, table_offset: usize) -> !PlistValue {
        const offset = _.offset_table[table_offset];
        if (offset < 8 || offset >= _.offset_table_offset || offset >= _.buffer.len) return error.InvalidObjectOffset;
        const marker = _.buffer[offset];
        const obj_type = (marker & 0xF0) >> 4;
        const obj_info = marker & 0x0F;

        if (obj_type == 0x0) {
            if (obj_info == 0x0 || obj_info == 0xF) return PlistValue.Null;
            if (obj_info == 0x8) return PlistValue { Bool: false };
            if (obj_info == 0x9) return PlistValue { Bool: true };
            return error.UnhandledSimpleType;
        }
        if (obj_type == 0x1) {
            if (obj_info > 4) return error.UnsupportedIntegerLength;
            const length: usize = @as(usize, 1) << @as(u6, @intCast(obj_info));
            return PlistValue { Int: readInteger(try _.readObjectBytes(offset + 1, length)) };
        }
        if (obj_type == 0x2) {
            if (obj_info > 3) return error.UnsupportedRealLength;
            const length: usize = @as(usize, 1) << @as(u6, @intCast(obj_info));
            const real_bytes = try _.readObjectBytes(offset + 1, length);
            if (length == 4) return PlistValue { Real: readFloat32BE(real_bytes) };
            if (length == 8) return PlistValue { Real: readFloat64BE(real_bytes) };
            return error.UnsupportedRealLength;
        }
        if (obj_type == 0x3) {
            if (obj_info != 3) return error.UnsupportedDateMarker;
            const secs = readFloat64BE(try _.readObjectBytes(offset + 1, 8));
            return PlistValue { Date: @as(f64, @floatFromInt(EPOCH)) + 1000.0 * secs };
        }
        if (obj_type == 0x4 || obj_type == 0x5) {
            const info = try _.readLengthAndOffset(offset, obj_info);
            if (info.length > @as(u64, _.config.max_object_size)) return error.MaxObjectSizeExceeded;
            const slice = try _.readObjectBytes(offset + info.data_offset, @as(usize, @intCast(info.length)));
            const copy = try unsafe { _.allocator.dupe(u8, slice) };
            return if (obj_type == 0x4) PlistValue { Data: copy } else PlistValue { String: copy };
        }
        if (obj_type == 0x6) {
            const info = try _.readLengthAndOffset(offset, obj_info);
            const byte_len: u128 = @as(u128, info.length) * 2;
            if (byte_len > @as(u128, _.config.max_object_size)) return error.MaxObjectSizeExceeded;
            const slice = try _.readObjectBytes(offset + info.data_offset, @as(usize, @intCast(byte_len)));
            return PlistValue { String: try utf16BeToUtf8(_.allocator, slice) };
        }
        if (obj_type == 0x8) {
            const length: usize = @as(usize, obj_info) + 1;
            if (length > 8) return error.UnsupportedUidLength;
            return PlistValue { Uid: UID.init(readUInt(try _.readObjectBytes(offset + 1, length))) };
        }
        if (obj_type == 0xA) {
            const info = try _.readLengthAndOffset(offset, obj_info);
            const refs_size: u128 = @as(u128, info.length) * @as(u128, _.object_ref_size);
            if (refs_size > @as(u128, _.config.max_object_size)) return error.MaxObjectSizeExceeded;
            const count: usize = @as(usize, @intCast(info.length));
            const refs = try _.readObjectBytes(offset + info.data_offset, @as(usize, @intCast(refs_size)));
            let items = try unsafe { _.allocator.alloc(PlistValue, count) };
            let filled: usize = 0;
            errdefer {
                for (k of 0..filled) items[k].deinit(_.allocator);
                unsafe { _.allocator.free(items); }
            }
            for (i of 0..count) {
                const ref_start = i * _.object_ref_size;
                const obj_ref: usize = @intCast(readUInt(refs[ref_start..(ref_start + _.object_ref_size)]));
                items[i] = try _.parseObject(obj_ref);
                filled += 1;
            }
            return PlistValue { Array: items };
        }
        if (obj_type == 0xD) {
            const info = try _.readLengthAndOffset(offset, obj_info);
            const refs_size: u128 = @as(u128, info.length) * 2 * @as(u128, _.object_ref_size);
            if (refs_size > @as(u128, _.config.max_object_size)) return error.MaxObjectSizeExceeded;
            const count: usize = @as(usize, @intCast(info.length));
            const refs = try _.readObjectBytes(offset + info.data_offset, @as(usize, @intCast(refs_size)));
            let entries = try unsafe { _.allocator.alloc(DictEntry, count) };
            let filled: usize = 0;
            errdefer {
                for (k of 0..filled) {
                    unsafe { _.allocator.free(entries[k].key); }
                    entries[k].value.deinit(_.allocator);
                }
                unsafe { _.allocator.free(entries); }
            }
            for (i of 0..count) {
                const key_start = i * _.object_ref_size;
                const val_start = (count + i) * _.object_ref_size;
                const key_ref: usize = @intCast(readUInt(refs[key_start..(key_start + _.object_ref_size)]));
                const val_ref: usize = @intCast(readUInt(refs[val_start..(val_start + _.object_ref_size)]));
                let key_obj = try _.parseObject(key_ref);
                const key_str = try plistValueToKeyString(_.allocator, &key_obj);
                errdefer { unsafe { _.allocator.free(key_str); } }
                entries[i] = DictEntry { key: key_str, value: try _.parseObject(val_ref) };
                filled += 1;
            }
            return PlistValue { Dict: entries };
        }
        return error.UnhandledType;
    }
}

fn plistValueToKeyString(allocator: std.mem.Allocator, key_obj: *PlistValue) -> ![]u8 {
    switch (key_obj.*) {
        PlistValue.String => |s| return s,
        PlistValue.Int => |n| return try std.fmt.allocPrint(allocator, "{d}", .{n}),
        PlistValue.Bool => |b| return try unsafe { allocator.dupe(u8, if (b) "true" else "false") },
        PlistValue.Null => return try unsafe { allocator.dupe(u8, "null") },
        PlistValue.Uid => |u| return try std.fmt.allocPrint(allocator, "UID({d})", .{u.id}),
        else => {
            key_obj.deinit(allocator);
            return try unsafe { allocator.dupe(u8, "") };
        },
    }
}

pub fn parseBufferWithConfig(allocator: std.mem.Allocator, buffer: []const u8, config: ParserConfig) -> !PlistValue {
    const trailer = try parseTrailer(buffer, config);
    const num_objects: usize = @intCast(trailer.num_objects);
    const offset_size: usize = @intCast(trailer.offset_size);
    const offset_table_offset: usize = @intCast(trailer.offset_table_offset);

    let offset_table = try unsafe { allocator.alloc(usize, num_objects) };
    defer { unsafe { allocator.free(offset_table); } }
    for (i of 0..num_objects) {
        const start = offset_table_offset + i * offset_size;
        const obj_offset = readUInt(buffer[start..(start + offset_size)]);
        if (obj_offset < 8 || obj_offset >= trailer.offset_table_offset) return error.InvalidObjectOffset;
        offset_table[i] = @intCast(obj_offset);
    }

    let objects_being_parsed = try unsafe { allocator.alloc(bool, num_objects) };
    defer { unsafe { allocator.free(objects_being_parsed); } }
    @memset(objects_being_parsed, false);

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

pub fn parseBuffer(allocator: std.mem.Allocator, buffer: []const u8) -> !PlistValue {
    return try parseBufferWithConfig(allocator, buffer, ParserConfig.init());
}

pub fn parseBufferList(allocator: std.mem.Allocator, buffer: []const u8) -> ![]PlistValue {
    const root = try parseBuffer(allocator, buffer);
    let list = try unsafe { allocator.alloc(PlistValue, 1) };
    list[0] = root;
    return list;
}

pub fn parseFileSync(allocator: std.mem.Allocator, file_path: []const u8) -> !PlistValue {
    const data = try std.fs.cwd().readFileAlloc(allocator, file_path, maxObjectSize);
    defer { unsafe { allocator.free(data); } }
    return try parseBuffer(allocator, data);
}
