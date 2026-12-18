// Port of `serde_cbor/src/ser.rs` — RFC 7049 / RFC 8949 CBOR Serializer
// supporting packed format, legacy enums, self-describe magic tag (55799),
// shortest IEEE-754 float encoding (f16 via `half`, f32, f64), definite &
// indefinite containers, `Value`, `Tagged(T)`, and comptime generic structs.

const std = @import("std");
import { f32_to_f16, f16_to_f32, f64_to_f16, f16_to_f64 } from "half";
import { CborError } from "./error.cp";
import { VecWrite, SliceWrite, CountingWrite, IoWrite } from "./write.cp";
import { TAG_SELF_DESCRIBE } from "./tags.cp";
import { Value, MapEntry } from "./value.cp";

// ============================================================================
// CBOR Major Type Constants (RFC 7049 Section 2.1)
// ============================================================================

export const MAJOR_UNSIGNED: u8 = 0 << 5;
export const MAJOR_NEGATIVE: u8 = 1 << 5;
export const MAJOR_BYTES: u8 = 2 << 5;
export const MAJOR_TEXT: u8 = 3 << 5;
export const MAJOR_ARRAY: u8 = 4 << 5;
export const MAJOR_MAP: u8 = 5 << 5;
export const MAJOR_TAG: u8 = 6 << 5;
export const MAJOR_SIMPLE_FLOAT: u8 = 7 << 5;

export const CBOR_FALSE: u8 = 0xf4;
export const CBOR_TRUE: u8 = 0xf5;
export const CBOR_NULL: u8 = 0xf6;
export const CBOR_UNDEFINED: u8 = 0xf7;
export const CBOR_SIMPLE_U8: u8 = 0xf8;
export const CBOR_F16: u8 = 0xf9;
export const CBOR_F32: u8 = 0xfa;
export const CBOR_F64: u8 = 0xfb;
export const CBOR_BREAK: u8 = 0xff;

/// Configuration flags for `Serializer`.
export struct SerializerConfig {
    /// Emit integer field indices instead of field names for structs (`packed_format`).
    packed_format: bool = false,
    /// Omit variant names for data-carrying enum variants in packed mode (`legacy_enums`).
    legacy_enums: bool = false,
    /// Prefer shortest lossless IEEE-754 float encoding (f16 -> f32 -> f64).
    minimal_floats: bool = false,
    /// Emit `0xd9 0xd9 0xf7` self-describe CBOR tag before top-level value.
    self_describe_prefix: bool = false,
}

/// Generic CBOR serializer over any writer `W` (`VecWrite`, `SliceWrite`,
/// `CountingWrite`, `IoWrite`). Mirrors `serde_cbor::Serializer<W>`.
export fn Serializer(comptime W: type) -> type {
    return struct {
        const Self = @This();

        writer: W,
        config: SerializerConfig,

        /// Creates a new `Serializer` with default RFC 7049 configuration.
        pub static fn init(writer: W) -> Self {
            return Self {
                writer: writer,
                config: SerializerConfig {},
            };
        }

        /// Creates a `Serializer` with explicit `SerializerConfig`.
        pub static fn initWithConfig(writer: W, config: SerializerConfig) -> Self {
            return Self { writer: writer, config: config };
        }

        /// Enables packed encoding (integer struct keys & unit enum indices).
        pub fn packedFormat(*_) -> *Self {
            _.config.packed_format = true;
            return _;
        }

        /// Enables legacy enum encoding (integer tags for all enum variants in packed mode).
        pub fn legacyEnums(*_) -> *Self {
            _.config.legacy_enums = true;
            return _;
        }

        /// Enables shortest lossless IEEE-754 float encoding (f16 via `half`, f32, f64).
        pub fn minimalFloats(*_) -> *Self {
            _.config.minimal_floats = true;
            return _;
        }

        /// Writes the CBOR self-describe magic tag (`55799` -> `0xd9 0xd9 0xf7`).
        pub fn selfDescribe(*_) -> !void {
            try _.writeTag(TAG_SELF_DESCRIBE);
        }

        /// Consumes the serializer and returns the underlying writer.
        pub fn intoInner() -> W {
            return _.writer;
        }

        // ====================================================================
        // Low-Level RFC 7049 Wire Primitives
        // ====================================================================

        /// Writes a CBOR type header `(major | additional_info)` + big-endian argument.
        pub fn writeTypeU64(*_, major: u8, val: u64) -> !void {
            if (val <= 23) {
                try _.writer.writeByte(major | @as(u8, @intCast(val)));
            } else if (val <= 0xff) {
                try _.writer.writeByte(major | 24);
                try _.writer.writeByte(@as(u8, @intCast(val)));
            } else if (val <= 0xffff) {
                try _.writer.writeByte(major | 25);
                try _.writer.writeU16Be(@as(u16, @intCast(val)));
            } else if (val <= 0xffff_ffff) {
                try _.writer.writeByte(major | 26);
                try _.writer.writeU32Be(@as(u32, @intCast(val)));
            } else {
                try _.writer.writeByte(major | 27);
                try _.writer.writeU64Be(val);
            }
        }

        pub fn writeNull(*_) -> !void {
            try _.writer.writeByte(CBOR_NULL);
        }

        pub fn writeUndefined(*_) -> !void {
            try _.writer.writeByte(CBOR_UNDEFINED);
        }

        pub fn writeBool(*_, b: bool) -> !void {
            try _.writer.writeByte(if (b) CBOR_TRUE else CBOR_FALSE);
        }

        pub fn writeSimple(*_, v: u8) -> !void {
            if (v <= 23) {
                try _.writer.writeByte(MAJOR_SIMPLE_FLOAT | v);
            } else if (v >= 32) {
                try _.writer.writeByte(CBOR_SIMPLE_U8);
                try _.writer.writeByte(v);
            } else {
                return CborError.UnassignedCode;
            }
        }

        pub fn writeUnsigned(*_, v: u64) -> !void {
            try _.writeTypeU64(MAJOR_UNSIGNED, v);
        }

        pub fn writeSigned(*_, v: i64) -> !void {
            if (v >= 0) {
                try _.writeTypeU64(MAJOR_UNSIGNED, @as(u64, @intCast(v)));
            } else {
                // CBOR negative integer encodes `-1 - n`
                const n: u64 = @intCast(-(@as(i128, v) + 1));
                try _.writeTypeU64(MAJOR_NEGATIVE, n);
            }
        }

        pub fn writeInt128(*_, v: i128) -> !void {
            if (v >= 0) {
                if (v > std.math.maxInt(u64)) return CborError.IntegerOverflow;
                try _.writeTypeU64(MAJOR_UNSIGNED, @as(u64, @intCast(v)));
            } else {
                const neg_arg: i128 = -(v + 1);
                if (neg_arg > std.math.maxInt(u64)) return CborError.IntegerOverflow;
                try _.writeTypeU64(MAJOR_NEGATIVE, @as(u64, @intCast(neg_arg)));
            }
        }

        /// Writes an IEEE-754 binary16 (f16) value using `packages/half`.
        pub fn writeF16Bits(*_, bits: u16) -> !void {
            try _.writer.writeByte(CBOR_F16);
            try _.writer.writeU16Be(bits);
        }

        /// Encodes `f32` as IEEE-754 f16 using `packages/half` and writes it.
        pub fn writeF16FromF32(*_, v: f32) -> !void {
            const bits = f32_to_f16(v);
            try _.writeF16Bits(bits);
        }

        pub fn writeF32(*_, v: f32) -> !void {
            if (_.config.minimal_floats) {
                const h = f32_to_f16(v);
                const back = f16_to_f32(h);
                if (f32ExactEqual(v, back)) {
                    try _.writeF16Bits(h);
                    return;
                }
            }
            const bits: u32 = @bitCast(v);
            try _.writer.writeByte(CBOR_F32);
            try _.writer.writeU32Be(bits);
        }

        pub fn writeF64(*_, v: f64) -> !void {
            if (_.config.minimal_floats) {
                const h = f64_to_f16(v);
                const back16 = f16_to_f64(h);
                if (f64ExactEqual(v, back16)) {
                    try _.writeF16Bits(h);
                    return;
                }
                const as32: f32 = @floatCast(v);
                const back32: f64 = @as(f64, as32);
                if (f64ExactEqual(v, back32)) {
                    const bits32: u32 = @bitCast(as32);
                    try _.writer.writeByte(CBOR_F32);
                    try _.writer.writeU32Be(bits32);
                    return;
                }
            }
            const bits: u64 = @bitCast(v);
            try _.writer.writeByte(CBOR_F64);
            try _.writer.writeU64Be(bits);
        }

        pub fn writeBytes(*_, data: []const u8) -> !void {
            try _.writeTypeU64(MAJOR_BYTES, @as(u64, data.len));
            try _.writer.writeAll(data);
        }

        pub fn writeIndefiniteBytesHeader(*_) -> !void {
            try _.writer.writeByte(MAJOR_BYTES | 31);
        }

        pub fn writeText(*_, text: []const u8) -> !void {
            try _.writeTypeU64(MAJOR_TEXT, @as(u64, text.len));
            try _.writer.writeAll(text);
        }

        pub fn writeIndefiniteTextHeader(*_) -> !void {
            try _.writer.writeByte(MAJOR_TEXT | 31);
        }

        pub fn writeArrayHeader(*_, len: usize) -> !void {
            try _.writeTypeU64(MAJOR_ARRAY, @as(u64, len));
        }

        pub fn writeIndefiniteArrayHeader(*_) -> !void {
            try _.writer.writeByte(MAJOR_ARRAY | 31);
        }

        pub fn writeMapHeader(*_, len: usize) -> !void {
            try _.writeTypeU64(MAJOR_MAP, @as(u64, len));
        }

        pub fn writeIndefiniteMapHeader(*_) -> !void {
            try _.writer.writeByte(MAJOR_MAP | 31);
        }

        pub fn writeTag(*_, tag_num: u64) -> !void {
            try _.writeTypeU64(MAJOR_TAG, tag_num);
        }

        pub fn writeBreak(*_) -> !void {
            try _.writer.writeByte(CBOR_BREAK);
        }

        // ====================================================================
        // Dynamic `Value` Serialization
        // ====================================================================

        pub fn writeValue(*_, val: *const Value) -> !void {
            switch (val.*) {
                .Null => try _.writeNull(),
                .Bool => |b| try _.writeBool(b),
                .Integer => |n| try _.writeInt128(n),
                .Float => |f| try _.writeF64(f),
                .Bytes => |b| try _.writeBytes(b),
                .Text => |t| try _.writeText(t),
                .Array => |arr| {
                    try _.writeArrayHeader(arr.len);
                    for (i of 0..arr.len) {
                        try _.writeValue(&arr[i]);
                    }
                },
                .Map => |entries| {
                    try _.writeMapHeader(entries.len);
                    for (i of 0..entries.len) {
                        try _.writeValue(&entries[i].key);
                        try _.writeValue(&entries[i].value);
                    }
                },
                .Tag => |entry| {
                    try _.writeTag(entry.tag);
                    try _.writeValue(&entry.value);
                },
            }
        }

        // ====================================================================
        // Generic Comptime Serialization (mirrors `serde::Serialize`)
        // ====================================================================

        pub fn serialize(*_, val: anytype) -> !void {
            const T = @TypeOf(val);
            if (T == Value) {
                try _.writeValue(&val);
                return;
            }
            const info = @typeInfo(T);
            switch (info) {
                .void, .null => try _.writeNull(),
                .bool => try _.writeBool(val),
                .int, .comptime_int => try _.writeInt128(@as(i128, val)),
                .float => |fl| {
                    if (fl.bits <= 32) {
                        try _.writeF32(@floatCast(val));
                    } else {
                        try _.writeF64(@floatCast(val));
                    }
                },
                .comptime_float => try _.writeF64(@as(f64, val)),
                .optional => {
                    if (inner := val) {
                        try _.serialize(inner);
                    } else {
                        try _.writeNull();
                    }
                },
                .@"enum" => |en| {
                    if (_.config.packed_format) {
                        inline for (idx of 0..en.field_names.len) {
                            if (@intFromEnum(val) == en.field_values[idx]) {
                                try _.writeUnsigned(@as(u64, idx));
                                return;
                            }
                        }
                    } else {
                        try _.writeText(@tagName(val));
                    }
                },
                .pointer => |ptr| {
                    if (ptr.size == .slice) {
                        if (ptr.child == u8) {
                            if (std.unicode.utf8ValidateSlice(val)) {
                                try _.writeText(val);
                            } else {
                                try _.writeBytes(val);
                            }
                        } else {
                            try _.writeArrayHeader(val.len);
                            for (i of 0..val.len) {
                                try _.serialize(val[i]);
                            }
                        }
                    } else if (ptr.size == .one) {
                        const cinfo = @typeInfo(ptr.child);
                        if (cinfo == .array and cinfo.array.child == u8) {
                            const s: []const u8 = val[0..];
                            try _.writeText(s);
                        } else {
                            try _.serialize(val.*);
                        }
                    } else {
                        return CborError.TypeMismatch;
                    }
                },
                .array => |arr_info| {
                    if (arr_info.child == u8) {
                        try _.writeBytes(val[0..]);
                    } else {
                        try _.writeArrayHeader(arr_info.len);
                        for (i of 0..arr_info.len) {
                            try _.serialize(val[i]);
                        }
                    }
                },
                .@"struct" => |st| {
                    if (@hasDecl(T, "IS_CBOR_TAGGED")) {
                        if (t := val.tag) {
                            try _.writeTag(t);
                        }
                        try _.serialize(val.value);
                        return;
                    }
                    try _.writeMapHeader(st.field_names.len);
                    inline for (idx of 0..st.field_names.len) {
                        const fname = st.field_names[idx];
                        if (_.config.packed_format) {
                            try _.writeUnsigned(@as(u64, idx));
                        } else {
                            try _.writeText(fname);
                        }
                        try _.serialize(@field(val, fname));
                    }
                },
                .@"union" => |un| {
                    if (un.tag_type == null) {
                        return CborError.WrongEnumFormat;
                    }
                    const active = std.meta.activeTag(val);
                    inline for (idx of 0..un.field_names.len) {
                        const fname = un.field_names[idx];
                        const FType = un.field_types[idx];
                        if (@intFromEnum(active) == idx) {
                            if (FType == void) {
                                if (_.config.packed_format) {
                                    try _.writeUnsigned(@as(u64, idx));
                                } else {
                                    try _.writeText(fname);
                                }
                            } else if (_.config.packed_format and _.config.legacy_enums) {
                                try _.writeArrayHeader(2);
                                try _.writeUnsigned(@as(u64, idx));
                                try _.serialize(@field(val, fname));
                            } else {
                                // Externally tagged serde format: { "VariantName": payload }
                                try _.writeMapHeader(1);
                                try _.writeText(fname);
                                try _.serialize(@field(val, fname));
                            }
                            return;
                        }
                    }
                },
                else => return CborError.TypeMismatch,
            }
        }
    };
}

fn f32ExactEqual(a: f32, b: f32) -> bool {
    if (std.math.isNan(a) and std.math.isNan(b)) return true;
    const ab: u32 = @bitCast(a);
    const bb: u32 = @bitCast(b);
    return ab == bb;
}

fn f64ExactEqual(a: f64, b: f64) -> bool {
    if (std.math.isNan(a) and std.math.isNan(b)) return true;
    const ab: u64 = @bitCast(a);
    const bb: u64 = @bitCast(b);
    return ab == bb;
}

// ============================================================================
// Top-Level Serialization Convenience Functions
// ============================================================================

/// Serializes `value` to a newly allocated CBOR byte slice (mirrors `serde_cbor::to_vec`).
export fn toVec(alloc: std.mem.Allocator, value: anytype) -> ![]u8 {
    let ser = Serializer(VecWrite).init(VecWrite.init(alloc));
    errdefer ser.writer.deinit();
    try ser.serialize(value);
    return try ser.writer.toOwnedSlice();
}

/// Serializes `value` using packed format (integer struct keys & enum indices).
/// Mirrors `serde_cbor::ser::to_vec_packed`.
export fn toVecPacked(alloc: std.mem.Allocator, value: anytype) -> ![]u8 {
    let ser = Serializer(VecWrite).init(VecWrite.init(alloc));
    errdefer ser.writer.deinit();
    * = ser.packedFormat();
    try ser.serialize(value);
    return try ser.writer.toOwnedSlice();
}

/// Serializes `value` with the CBOR self-describe magic prefix (`0xd9 0xd9 0xf7`).
export fn toVecSelfDescribed(alloc: std.mem.Allocator, value: anytype) -> ![]u8 {
    let ser = Serializer(VecWrite).init(VecWrite.init(alloc));
    errdefer ser.writer.deinit();
    try ser.selfDescribe();
    try ser.serialize(value);
    return try ser.writer.toOwnedSlice();
}

/// Serializes `value` into a caller-provided fixed byte slice with zero heap allocation.
/// Returns the written prefix slice or `CborError.ScratchTooSmall`.
export fn toSlice(buf: []u8, value: anytype) -> ![]u8 {
    let ser = Serializer(SliceWrite).init(SliceWrite.init(buf));
    try ser.serialize(value);
    return ser.writer.written();
}

/// Serializes `value` into any writer exposing `writeAll([]const u8) -> !void`.
export fn toWriter(writer: anytype, value: anytype) -> !usize {
    const W = @TypeOf(writer);
    let ser = Serializer(IoWrite(W)).init(IoWrite(W).init(writer));
    try ser.serialize(value);
    return ser.writer.bytesWritten();
}

/// Computes the exact encoded CBOR byte length of `value` without allocating.
export fn encodedSize(value: anytype) -> !usize {
    let ser = Serializer(CountingWrite).init(CountingWrite.init());
    try ser.serialize(value);
    return ser.writer.len();
}
