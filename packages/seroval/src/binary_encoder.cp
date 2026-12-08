const std = @import("std");
import { readU16LE, readU32LE, writeU16LE, writeU32LE } from "cap:bin";
import {
    SerovalConstant, ObjectFlag, WellKnownSymbol, ErrorKind,
    TypedArrayTag, BigIntTypedArrayTag, TemporalKind,
} from "./constants.cp";
import { SerovalError } from "./errors.cp";
import {
    NO_VAL, ValueKind, ValuePool, ReferenceMap, PluginRegistry,
} from "./value.cp";

pub const BINARY_MAGIC: [4]u8 = [ 'S', 'R', 'V', 1 ];
pub const STRING_UTF16_FLAG: u32 = 0x80000000;
pub const STRING_LENGTH_MASK: u32 = 0x7FFFFFFF;
pub const BIGINT_NEGATIVE_FLAG: u32 = 0x80000000;
pub const BIGINT_LENGTH_MASK: u32 = 0x7FFFFFFF;
pub const INITIAL_WRITER_CAPACITY: usize = 1024;
pub const MAX_RETAINED_CAPACITY: usize = 65536;
pub const MAX_REGEXP_SOURCE_LENGTH: usize = 20000;

pub enum BinTag: u8 {
    Constant = 0,
    Number = 1,
    String = 2,
    BigInt = 3,
    Ref = 4,
    Date = 5,
    RegExp = 6,
    Array = 7,
    Hole = 8,
    Object = 9,
    NullObject = 10,
    Set = 11,
    Map = 12,
    Error = 13,
    AggregateError = 14,
    ArrayBuffer = 15,
    TypedArray = 16,
    BigIntTypedArray = 17,
    DataView = 18,
    WKSymbol = 19,
    Boxed = 20,
    ExternalRef = 21,
    Promise = 22,
    Sequence = 23,
    Stream = 24,
    Temporal = 25,
    OpaqueRef = 26,
    Custom = 27,
    EndOfStream = 255,
}

pub struct ByteWriter {
    pub allocator: std.mem.Allocator,
    pub bytes: std.ArrayList(u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator): ByteWriter {
        return ByteWriter{ allocator: allocator, bytes: .empty };
    }

    pub fn deinit(*_) {
        _.bytes.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.bytes.items.len;
    }

    pub fn writeByte(*_, v: u8): !void {
        try _.bytes.append(_.allocator, v);
    }

    pub fn writeU16(*_, v: u16): !void {
        let tmp: [2]u8 = undefined;
        * = writeU16LE(&tmp, 0, v);
        try _.bytes.appendSlice(_.allocator, &tmp);
    }

    pub fn writeU32(*_, v: u32): !void {
        let tmp: [4]u8 = undefined;
        * = writeU32LE(&tmp, 0, v);
        try _.bytes.appendSlice(_.allocator, &tmp);
    }

    pub fn writeI32(*_, v: i32): !void {
        const u: u32 = @bitCast(v);
        try _.writeU32(u);
    }

    pub fn writeF64(*_, v: f64): !void {
        const bits: u64 = @bitCast(v);
        try _.writeU32(@intCast(bits & 0xFFFFFFFF));
        try _.writeU32(@intCast((bits >> 32) & 0xFFFFFFFF));
    }

    pub fn writeBytes(*_, data: []const u8): !void {
        try _.bytes.appendSlice(_.allocator, data);
    }

    pub fn writeString(*_, s: []const u8): !void {
        const slen: u32 = @intCast(s.len);
        try _.writeU32(slen & STRING_LENGTH_MASK);
        try _.writeBytes(s);
    }

    pub fn writeStringUtf16Units(*_, units: []const u16): !void {
        const byte_len: u32 = @intCast(units.len * 2);
        try _.writeU32((byte_len & STRING_LENGTH_MASK) | STRING_UTF16_FLAG);
        let i: usize = 0;
        while (i < units.len) : (i += 1) {
            try _.writeU16(units[i]);
        }
    }

    pub fn writeBigIntDecimal(*_, decimal_str: []const u8): !void {
        let neg = false;
        let digits = decimal_str;
        if (digits.len > 0 && digits[0] == '-') {
            neg = true;
            digits = digits[1..];
        } else if (digits.len > 0 && digits[0] == '+') {
            digits = digits[1..];
        }
        const dlen: u32 = @intCast(digits.len);
        const header: u32 = (dlen & BIGINT_LENGTH_MASK) | (if (neg) BIGINT_NEGATIVE_FLAG else 0);
        try _.writeU32(header);
        try _.writeBytes(digits);
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.bytes.toOwnedSlice(_.allocator);
    }
}

pub struct ByteReader {
    pub data: []const u8,
    pub offset: usize = 0,

    pub static fn init(data: []const u8): ByteReader {
        return ByteReader{ data: data, offset: 0 };
    }

    pub fn remaining(): usize {
        if (_.offset >= _.data.len) return 0;
        return _.data.len - _.offset;
    }

    pub fn readByte(*_): !u8 {
        if (_.offset >= _.data.len) return error.MalformedBinarySource;
        const b = _.data[_.offset];
        _.offset += 1;
        return b;
    }

    pub fn readU16(*_): !u16 {
        if (_.offset + 2 > _.data.len) return error.MalformedBinarySource;
        const v = readU16LE(_.data, _.offset) ?? return error.MalformedBinarySource;
        _.offset += 2;
        return v;
    }

    pub fn readU32(*_): !u32 {
        if (_.offset + 4 > _.data.len) return error.MalformedBinarySource;
        const v = readU32LE(_.data, _.offset) ?? return error.MalformedBinarySource;
        _.offset += 4;
        return v;
    }

    pub fn readI32(*_): !i32 {
        const u = try _.readU32();
        return @bitCast(u);
    }

    pub fn readF64(*_): !f64 {
        const lo: u64 = @as(u64, try _.readU32());
        const hi: u64 = @as(u64, try _.readU32());
        const bits: u64 = lo | (hi << 32);
        return @bitCast(bits);
    }

    pub fn readSlice(*_, n: usize): ![]const u8 {
        if (_.offset + n > _.data.len) return error.MalformedBinarySource;
        const s = _.data[_.offset .. _.offset + n];
        _.offset += n;
        return s;
    }

    pub fn readStringAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        const hdr = try _.readU32();
        const is_utf16 = (hdr & STRING_UTF16_FLAG) != 0;
        const byte_len: usize = @intCast(hdr & STRING_LENGTH_MASK);
        const raw = try _.readSlice(byte_len);
        if (!is_utf16) {
            return try allocator.dupe(u8, raw);
        }
        // Decode UTF-16LE code units to UTF-8
        if ((byte_len & 1) != 0) return error.MalformedBinarySource;
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i + 2 <= raw.len) : (i += 2) {
            const cu = readU16LE(raw, i) ?? return error.MalformedBinarySource;
            if (cu < 0x80) {
                try out.append(allocator, @intCast(cu));
            } else if (cu < 0x800) {
                try out.append(allocator, @intCast(0xC0 | (cu >> 6)));
                try out.append(allocator, @intCast(0x80 | (cu & 0x3F)));
            } else {
                try out.append(allocator, @intCast(0xE0 | (cu >> 12)));
                try out.append(allocator, @intCast(0x80 | ((cu >> 6) & 0x3F)));
                try out.append(allocator, @intCast(0x80 | (cu & 0x3F)));
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn readBigIntDecimalAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        const hdr = try _.readU32();
        const is_neg = (hdr & BIGINT_NEGATIVE_FLAG) != 0;
        const dlen: usize = @intCast(hdr & BIGINT_LENGTH_MASK);
        const raw = try _.readSlice(dlen);
        if (is_neg) {
            return try std.fmt.allocPrint(allocator, "-{s}", .{raw});
        }
        return try allocator.dupe(u8, raw);
    }
}

pub struct BinaryEncoderOptions {
    pub depth_limit: usize = 1000,
    pub max_array_length: usize = 1000000,
    pub max_array_buffer_length: usize = 64 * 1024 * 1024,
    pub refs: (*const ReferenceMap)? = null,
    pub plugins: (*const PluginRegistry)? = null,
    pub aborted: bool = false,
}

struct BinRefMap {
    value_id: usize,
    ref_id: u32,
}

pub struct BinarySerializer {
    pub allocator: std.mem.Allocator,
    pub pool: *const ValuePool,
    pub options: BinaryEncoderOptions,
    pub writer: ByteWriter,
    pub seen: std.ArrayList(BinRefMap) = .empty,
    pub next_ref_id: u32 = 0,

    pub static fn init(allocator: std.mem.Allocator, pool: *const ValuePool, options: BinaryEncoderOptions): BinarySerializer {
        return BinarySerializer{
            allocator: allocator,
            pool: pool,
            options: options,
            writer: ByteWriter.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.writer.deinit();
        _.seen.deinit(_.allocator);
    }

    fn lookupRef(value_id: usize): u32? {
        let i: usize = 0;
        while (i < _.seen.items.len) : (i += 1) {
            if (_.seen.items[i].value_id == value_id) return _.seen.items[i].ref_id;
        }
        return null;
    }

    fn assignRef(*_, value_id: usize): !u32 {
        const rid = _.next_ref_id;
        _.next_ref_id += 1;
        try _.seen.append(_.allocator, BinRefMap{ value_id: value_id, ref_id: rid });
        return rid;
    }

    pub fn encodeValue(*_, value_id: usize, depth: usize): !void {
        if (_.options.aborted) return error.Aborted;
        if (depth > _.options.depth_limit) return error.DepthLimit;

        if (value_id == NO_VAL) {
            try _.writer.writeByte(@intFromEnum(BinTag.Hole));
            return;
        }

        const v = _.pool.get(value_id);

        if (v.kind == ValueKind.Constant) {
            try _.writer.writeByte(@intFromEnum(BinTag.Constant));
            try _.writer.writeByte(@intFromEnum(v.constant));
            return;
        }
        if (v.kind == ValueKind.Number) {
            try _.writer.writeByte(@intFromEnum(BinTag.Number));
            try _.writer.writeF64(v.num_val);
            return;
        }
        if (v.kind == ValueKind.String) {
            try _.writer.writeByte(@intFromEnum(BinTag.String));
            try _.writer.writeString(v.str_val);
            return;
        }
        if (v.kind == ValueKind.BigInt) {
            try _.writer.writeByte(@intFromEnum(BinTag.BigInt));
            try _.writer.writeBigIntDecimal(v.str_val);
            return;
        }

        if (existing := _.lookupRef(value_id)) {
            try _.writer.writeByte(@intFromEnum(BinTag.Ref));
            try _.writer.writeU32(existing);
            return;
        }

        if (rmap := _.options.refs) {
            if (rkey := rmap.getKeyForValue(value_id)) {
                const rid = try _.assignRef(value_id);
                try _.writer.writeByte(@intFromEnum(BinTag.ExternalRef));
                try _.writer.writeU32(rid);
                try _.writer.writeString(rkey);
                return;
            }
        }

        const rid = try _.assignRef(value_id);

        if (v.kind == ValueKind.Reference) {
            try _.writer.writeByte(@intFromEnum(BinTag.ExternalRef));
            try _.writer.writeU32(rid);
            try _.writer.writeString(v.str_val);
            return;
        }
        if (v.kind == ValueKind.OpaqueReference) {
            try _.writer.writeByte(@intFromEnum(BinTag.OpaqueRef));
            try _.writer.writeU32(rid);
            try _.writer.writeString(v.str_val);
            return;
        }
        if (v.kind == ValueKind.WKSymbol) {
            try _.writer.writeByte(@intFromEnum(BinTag.WKSymbol));
            try _.writer.writeU32(rid);
            try _.writer.writeByte(@intFromEnum(v.symbol_tag));
            return;
        }
        if (v.kind == ValueKind.Date) {
            try _.writer.writeByte(@intFromEnum(BinTag.Date));
            try _.writer.writeU32(rid);
            try _.writer.writeString(v.str_val);
            return;
        }
        if (v.kind == ValueKind.RegExp) {
            try _.writer.writeByte(@intFromEnum(BinTag.RegExp));
            try _.writer.writeU32(rid);
            try _.writer.writeString(v.str_val);
            try _.writer.writeString(v.str_val2);
            return;
        }
        if (v.kind == ValueKind.Temporal) {
            try _.writer.writeByte(@intFromEnum(BinTag.Temporal));
            try _.writer.writeU32(rid);
            try _.writer.writeByte(@intFromEnum(v.temporal_kind));
            try _.writer.writeString(v.str_val);
            return;
        }
        if (v.kind == ValueKind.ArrayBuffer) {
            if (v.bytes.len > _.options.max_array_buffer_length) return error.ArrayBufferLengthLimit;
            try _.writer.writeByte(@intFromEnum(BinTag.ArrayBuffer));
            try _.writer.writeU32(rid);
            try _.writer.writeU32(@intCast(v.bytes.len));
            try _.writer.writeBytes(v.bytes);
            return;
        }
        if (v.kind == ValueKind.TypedArray) {
            try _.writer.writeByte(@intFromEnum(BinTag.TypedArray));
            try _.writer.writeU32(rid);
            try _.writer.writeByte(@intFromEnum(v.typed_array_tag));
            try _.writer.writeU32(@intCast(v.byte_offset));
            try _.writer.writeU32(@intCast(v.byte_length));
            try _.encodeValue(v.inner_id, depth + 1);
            return;
        }
        if (v.kind == ValueKind.BigIntTypedArray) {
            try _.writer.writeByte(@intFromEnum(BinTag.BigIntTypedArray));
            try _.writer.writeU32(rid);
            try _.writer.writeByte(@intFromEnum(v.bigint_typed_array_tag));
            try _.writer.writeU32(@intCast(v.byte_offset));
            try _.writer.writeU32(@intCast(v.byte_length));
            try _.encodeValue(v.inner_id, depth + 1);
            return;
        }
        if (v.kind == ValueKind.DataView) {
            try _.writer.writeByte(@intFromEnum(BinTag.DataView));
            try _.writer.writeU32(rid);
            try _.writer.writeU32(@intCast(v.byte_offset));
            try _.writer.writeU32(@intCast(v.byte_length));
            try _.encodeValue(v.inner_id, depth + 1);
            return;
        }
        if (v.kind == ValueKind.Boxed) {
            try _.writer.writeByte(@intFromEnum(BinTag.Boxed));
            try _.writer.writeU32(rid);
            try _.encodeValue(v.inner_id, depth + 1);
            return;
        }
        if (v.kind == ValueKind.Promise) {
            try _.writer.writeByte(@intFromEnum(BinTag.Promise));
            try _.writer.writeU32(rid);
            try _.writer.writeByte(if (v.resolved) 1 else 0);
            try _.encodeValue(v.inner_id, depth + 1);
            return;
        }
        if (v.kind == ValueKind.Custom) {
            if (preg := _.options.plugins) {
                if (!preg.has(v.custom_tag)) return error.MissingPlugin;
            }
            try _.writer.writeByte(@intFromEnum(BinTag.Custom));
            try _.writer.writeU32(rid);
            try _.writer.writeString(v.custom_tag);
            try _.encodeValue(v.inner_id, depth + 1);
            return;
        }
        if (v.kind == ValueKind.Array) {
            if (v.items.items.len > _.options.max_array_length) return error.ArrayLengthLimit;
            try _.writer.writeByte(@intFromEnum(BinTag.Array));
            try _.writer.writeU32(rid);
            try _.writer.writeByte(@intFromEnum(v.object_flag));
            try _.writer.writeU32(@intCast(v.items.items.len));
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                try _.encodeValue(v.items.items[i], depth + 1);
            }
            return;
        }
        if (v.kind == ValueKind.Object) {
            try _.writer.writeByte(@intFromEnum(if (v.null_proto) BinTag.NullObject else BinTag.Object));
            try _.writer.writeU32(rid);
            try _.writer.writeByte(@intFromEnum(v.object_flag));
            try _.writer.writeU32(@intCast(v.props.items.len));
            let i: usize = 0;
            while (i < v.props.items.len) : (i += 1) {
                try _.writer.writeString(v.props.items[i].key);
                try _.encodeValue(v.props.items[i].value_id, depth + 1);
            }
            return;
        }
        if (v.kind == ValueKind.Set) {
            try _.writer.writeByte(@intFromEnum(BinTag.Set));
            try _.writer.writeU32(rid);
            try _.writer.writeU32(@intCast(v.items.items.len));
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                try _.encodeValue(v.items.items[i], depth + 1);
            }
            return;
        }
        if (v.kind == ValueKind.Map) {
            try _.writer.writeByte(@intFromEnum(BinTag.Map));
            try _.writer.writeU32(rid);
            try _.writer.writeU32(@intCast(v.map_entries.items.len));
            let i: usize = 0;
            while (i < v.map_entries.items.len) : (i += 1) {
                try _.encodeValue(v.map_entries.items[i].key_id, depth + 1);
                try _.encodeValue(v.map_entries.items[i].value_id, depth + 1);
            }
            return;
        }
        if (v.kind == ValueKind.Error) {
            try _.writer.writeByte(@intFromEnum(BinTag.Error));
            try _.writer.writeU32(rid);
            try _.writer.writeByte(@intFromEnum(v.error_kind));
            try _.writer.writeString(v.str_val);
            try _.writer.writeString(v.str_val2);
            try _.writer.writeU32(@intCast(v.props.items.len));
            let i: usize = 0;
            while (i < v.props.items.len) : (i += 1) {
                try _.writer.writeString(v.props.items[i].key);
                try _.encodeValue(v.props.items[i].value_id, depth + 1);
            }
            return;
        }
        if (v.kind == ValueKind.AggregateError) {
            try _.writer.writeByte(@intFromEnum(BinTag.AggregateError));
            try _.writer.writeU32(rid);
            try _.writer.writeString(v.str_val);
            try _.writer.writeString(v.str_val2);
            try _.writer.writeU32(@intCast(v.items.items.len));
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                try _.encodeValue(v.items.items[i], depth + 1);
            }
            try _.writer.writeU32(@intCast(v.props.items.len));
            i = 0;
            while (i < v.props.items.len) : (i += 1) {
                try _.writer.writeString(v.props.items[i].key);
                try _.encodeValue(v.props.items[i].value_id, depth + 1);
            }
            return;
        }
        if (v.kind == ValueKind.Sequence) {
            try _.writer.writeByte(@intFromEnum(BinTag.Sequence));
            try _.writer.writeU32(rid);
            try _.writer.writeU32(@intCast(v.items.items.len));
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                try _.encodeValue(v.items.items[i], depth + 1);
            }
            return;
        }
        if (v.kind == ValueKind.Stream) {
            try _.writer.writeByte(@intFromEnum(BinTag.Stream));
            try _.writer.writeU32(rid);
            try _.writer.writeByte(if (v.is_live_stream) 1 else 0);
            try _.writer.writeU32(@intCast(v.items.items.len));
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                try _.encodeValue(v.items.items[i], depth + 1);
            }
            return;
        }
        return error.UnsupportedType;
    }

    pub fn serializeRoot(*_, root_id: usize): ![]u8 {
        try _.writer.writeBytes(&BINARY_MAGIC);
        try _.encodeValue(root_id, 0);
        try _.writer.writeByte(@intFromEnum(BinTag.EndOfStream));
        return try _.writer.toOwnedSlice();
    }
}

pub fn binarySerialize(
    allocator: std.mem.Allocator,
    pool: *const ValuePool,
    root_id: usize,
    options: BinaryEncoderOptions,
): ![]u8 {
    let ser = BinarySerializer.init(allocator, pool, options);
    defer ser.deinit();
    return try ser.serializeRoot(root_id);
}
