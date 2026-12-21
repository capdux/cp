// WebAssembly binary encoding primitives built on `cap:leb128`.
// Ported from crates.io/wast@264.0.0 src/encode.rs.

import {
    encodeU64,
    encodeI64,
    decodeU64,
    decodeI64,
    encodedLenU64,
    encodedLenI64,
    MAX_U64_BYTES,
    MAX_I64_BYTES,
} from "cap:leb128";

const std = @import("std");

/// Core WebAssembly binary magic header: `\0asm` + version 1.
pub const CORE_WASM_HEADER: [8]u8 = [0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00];

/// Component Model binary magic header: `\0asm` + version 0x0d, layer 0x01.
pub const COMPONENT_WASM_HEADER: [8]u8 = [0x00, 0x61, 0x73, 0x6d, 0x0d, 0x00, 0x01, 0x00];

/// Core WebAssembly standard section IDs.
pub const SEC_CUSTOM: u8 = 0;
pub const SEC_TYPE: u8 = 1;
pub const SEC_IMPORT: u8 = 2;
pub const SEC_FUNCTION: u8 = 3;
pub const SEC_TABLE: u8 = 4;
pub const SEC_MEMORY: u8 = 5;
pub const SEC_GLOBAL: u8 = 6;
pub const SEC_EXPORT: u8 = 7;
pub const SEC_START: u8 = 8;
pub const SEC_ELEMENT: u8 = 9;
pub const SEC_CODE: u8 = 10;
pub const SEC_DATA: u8 = 11;
pub const SEC_DATA_COUNT: u8 = 12;
pub const SEC_TAG: u8 = 13;

/// Component Model standard section IDs.
pub const COMP_SEC_CUSTOM: u8 = 0;
pub const COMP_SEC_CORE_MODULE: u8 = 1;
pub const COMP_SEC_CORE_INSTANCE: u8 = 2;
pub const COMP_SEC_CORE_TYPE: u8 = 3;
pub const COMP_SEC_COMPONENT: u8 = 4;
pub const COMP_SEC_INSTANCE: u8 = 5;
pub const COMP_SEC_ALIAS: u8 = 6;
pub const COMP_SEC_TYPE: u8 = 7;
pub const COMP_SEC_CANON: u8 = 8;
pub const COMP_SEC_START: u8 = 9;
pub const COMP_SEC_IMPORT: u8 = 10;
pub const COMP_SEC_EXPORT: u8 = 11;
pub const COMP_SEC_VALUE: u8 = 12;

/// Controls whether a custom section is emitted and where.
pub enum GenerateDwarf {
    None,
    Lines,
    Full,
}

/// Binary encoding options mirroring `wast::core::EncodeOptions`.
pub struct EncodeOptions {
    pub dwarf: GenerateDwarf,
    pub names_subsections: bool,
    pub emit_name_section: bool,

    pub static fn default(): EncodeOptions {
        return EncodeOptions {
            dwarf: GenerateDwarf.None,
            names_subsections: false,
            emit_name_section: false,
        };
    }

    pub fn dwarfMode(*_, mode: GenerateDwarf): *EncodeOptions {
        _.dwarf = mode;
        return _;
    }

    pub fn names(*_, enable: bool): *EncodeOptions {
        _.emit_name_section = enable;
        _.names_subsections = enable;
        return _;
    }
}

/// Low-level WebAssembly binary encoder buffer backed by `cap:leb128`.
pub struct BinaryWriter {
    pub alloc: std.mem.Allocator,
    pub buf: std.ArrayListUnmanaged(u8),

    pub static fn init(alloc: std.mem.Allocator): BinaryWriter {
        return BinaryWriter {
            alloc: alloc,
            buf: std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }

    pub fn bytes(): []const u8 {
        return _.buf.items;
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    pub fn toOwnedSlice(*_): []u8! {
        return _.buf.toOwnedSlice(_.alloc);
    }

    /// Writes the 8-byte core WebAssembly module header.
    pub fn writeCoreHeader(*_): void! {
        try _.buf.appendSlice(_.alloc, CORE_WASM_HEADER[0..]);
    }

    /// Writes the 8-byte WebAssembly Component Model header.
    pub fn writeComponentHeader(*_): void! {
        try _.buf.appendSlice(_.alloc, COMPONENT_WASM_HEADER[0..]);
    }

    /// Appends a single raw byte.
    pub fn writeByte(*_, b: u8): void! {
        try _.buf.append(_.alloc, b);
    }

    /// Appends a raw byte slice verbatim.
    pub fn writeBytes(*_, data: []const u8): void! {
        try _.buf.appendSlice(_.alloc, data);
    }

    /// Encodes a `u32` using ULEB128 via `cap:leb128`.
    pub fn writeU32(*_, val: u32): void! {
        let tmp: [MAX_U64_BYTES]u8 = undefined;
        const n = try encodeU64(tmp[0..], @as(u64, val));
        try _.buf.appendSlice(_.alloc, tmp[0..n]);
    }

    /// Encodes a `u64` using ULEB128 via `cap:leb128`.
    pub fn writeU64(*_, val: u64): void! {
        let tmp: [MAX_U64_BYTES]u8 = undefined;
        const n = try encodeU64(tmp[0..], val);
        try _.buf.appendSlice(_.alloc, tmp[0..n]);
    }

    /// Encodes a `usize` using ULEB128 via `cap:leb128`.
    pub fn writeUsize(*_, val: usize): void! {
        try _.writeU64(@as(u64, @intCast(val)));
    }

    /// Encodes a signed `i32` using SLEB128 via `cap:leb128`.
    pub fn writeI32(*_, val: i32): void! {
        let tmp: [MAX_I64_BYTES]u8 = undefined;
        const n = try encodeI64(tmp[0..], @as(i64, val));
        try _.buf.appendSlice(_.alloc, tmp[0..n]);
    }

    /// Encodes a signed `i64` using SLEB128 via `cap:leb128`.
    pub fn writeI64(*_, val: i64): void! {
        let tmp: [MAX_I64_BYTES]u8 = undefined;
        const n = try encodeI64(tmp[0..], val);
        try _.buf.appendSlice(_.alloc, tmp[0..n]);
    }

    /// Encodes a 33-bit signed integer (used for block types & heap types).
    pub fn writeS33(*_, val: i64): void! {
        try _.writeI64(val);
    }

    /// Encodes a 32-bit IEEE 754 float in little-endian byte order.
    pub fn writeF32Bits(*_, bits: u32): void! {
        let arr: [4]u8 = undefined;
        std.mem.writeInt(u32, &arr, bits, std.builtin.Endian.little);
        try _.buf.appendSlice(_.alloc, arr[0..]);
    }

    /// Encodes a 64-bit IEEE 754 float in little-endian byte order.
    pub fn writeF64Bits(*_, bits: u64): void! {
        let arr: [8]u8 = undefined;
        std.mem.writeInt(u64, &arr, bits, std.builtin.Endian.little);
        try _.buf.appendSlice(_.alloc, arr[0..]);
    }

    /// Encodes a 16-byte SIMD v128 constant.
    pub fn writeV128(*_, bytes_16: [16]u8): void! {
        try _.buf.appendSlice(_.alloc, bytes_16[0..]);
    }

    /// Encodes a fixed 4-byte little-endian unsigned integer.
    pub fn writeLeU32(*_, val: u32): void! {
        let arr: [4]u8 = undefined;
        std.mem.writeInt(u32, &arr, val, std.builtin.Endian.little);
        try _.buf.appendSlice(_.alloc, arr[0..]);
    }

    /// Encodes a fixed 8-byte little-endian unsigned integer.
    pub fn writeLeU64(*_, val: u64): void! {
        let arr: [8]u8 = undefined;
        std.mem.writeInt(u64, &arr, val, std.builtin.Endian.little);
        try _.buf.appendSlice(_.alloc, arr[0..]);
    }

    /// Encodes a length-prefixed UTF-8 name / string.
    pub fn writeName(*_, s: []const u8): void! {
        try _.writeUsize(s.len);
        try _.buf.appendSlice(_.alloc, s);
    }

    /// Encodes a length-prefixed raw byte blob (e.g. code body or byte vector).
    pub fn writeByteVec(*_, data: []const u8): void! {
        try _.writeUsize(data.len);
        try _.buf.appendSlice(_.alloc, data);
    }

    /// Encodes a section with `section_id`, ULEB128 byte length, and payload.
    pub fn writeSection(*_, section_id: u8, payload: []const u8): void! {
        try _.writeByte(section_id);
        try _.writeUsize(payload.len);
        try _.writeBytes(payload);
    }

    /// Encodes a custom section with `name` and raw `data`.
    pub fn writeCustomSection(*_, name: []const u8, data: []const u8): void! {
        const name_len_bytes = encodedLenU64(@as(u64, @intCast(name.len)));
        const total_len = name_len_bytes + name.len + data.len;
        try _.writeByte(SEC_CUSTOM);
        try _.writeUsize(total_len);
        try _.writeName(name);
        try _.writeBytes(data);
    }

    /// Encodes a prefixed opcode (e.g. `0xfc`, `0xfd`, `0xfe`, `0xfb`) + ULEB128 sub-opcode.
    pub fn writePrefixedOp(*_, prefix: u8, sub_op: u32): void! {
        try _.writeByte(prefix);
        try _.writeU32(sub_op);
    }

    /// Encodes a boolean as 0x00 or 0x01.
    pub fn writeBool(*_, b: bool): void! {
        try _.writeByte(if (b) 0x01 else 0x00);
    }
}

/// Computes the ULEB128 encoded length of a u32 value.
pub fn u32EncodedLen(val: u32): usize {
    return encodedLenU64(@as(u64, val));
}

/// Computes the SLEB128 encoded length of an i64 value.
pub fn i64EncodedLen(val: i64): usize {
    return encodedLenI64(val);
}

/// Decodes a ULEB128 u32 from `data` (helper for binary verification and tests).
pub fn decodeU32From(data: []const u8): u32! {
    const res = try decodeU64(data);
    if (res.value > 0xFFFFFFFF) return error.Overflow;
    return @as(u32, @intCast(res.value));
}

/// Decodes a SLEB128 i32 from `data` (helper for binary verification and tests).
pub fn decodeI32From(data: []const u8): i32! {
    const res = try decodeI64(data);
    if (res.value < -2147483648 || res.value > 2147483647) return error.Overflow;
    return @as(i32, @intCast(res.value));
}

/// Represents a raw custom section ready for emission.
pub struct EncodedSection {
    pub id: u8,
    pub data: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.data); }
    }
}

/// Helper to build a length-prefixed vector section of `count` items.
pub struct SectionBuilder {
    pub writer: BinaryWriter,
    pub section_id: u8,
    pub count: u32,

    pub static fn init(alloc: std.mem.Allocator, section_id: u8): SectionBuilder {
        return SectionBuilder {
            writer: BinaryWriter.init(alloc),
            section_id: section_id,
            count: 0,
        };
    }

    pub fn deinit(*_) {
        _.writer.deinit();
    }

    pub fn increment(*_) {
        _.count += 1;
    }

    /// Flushes this section into `out` if `count > 0`.
    pub fn finishInto(*_, out: *BinaryWriter): void! {
        if (_.count == 0) return;
        const count_len = encodedLenU64(@as(u64, _.count));
        const total = count_len + _.writer.len();
        try out.writeByte(_.section_id);
        try out.writeUsize(total);
        try out.writeU32(_.count);
        try out.writeBytes(_.writer.bytes());
    }

    /// Flushes this section unconditionally (even if empty, e.g., when explicitly needed).
    pub fn finishAlwaysInto(*_, out: *BinaryWriter): void! {
        const count_len = encodedLenU64(@as(u64, _.count));
        const total = count_len + _.writer.len();
        try out.writeByte(_.section_id);
        try out.writeUsize(total);
        try out.writeU32(_.count);
        try out.writeBytes(_.writer.bytes());
    }
}
