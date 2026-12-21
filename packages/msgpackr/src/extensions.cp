// msgpackr built-in extensions: TypedArrays, Bundled Strings (0x62), RefTable (0x69/0x70),
// Shared Structure persistence (saveStructures/getStructures), and wire inspection helpers
const std = @import("std");
import { bytesEq } from "cap:bin";
import {
    BUNDLED_STRINGS_EXT_TYPE, REF_DEF_EXT_TYPE, REF_EXT_TYPE,
    MsgpackrError, Options, Value, ValueKind, MapEntry,
    getU16BE, getU32BE, getU64BE, putU16BE, putU32BE, putU64BE,
} from "./types.cp";
import { StructureTable, RecordStructure } from "./structures.cp";
import { Packr } from "./pack.cp";
import { Unpackr } from "./unpack.cp";

pub const TYPED_ARRAY_EXT_TYPE: i8 = 0x74; // 't'

pub enum TypedArrayKind {
    Int8,
    Uint8,
    Uint8Clamped,
    Int16,
    Uint16,
    Int32,
    Uint32,
    Float32,
    Float64,
    BigInt64,
    BigUint64,
}

pub fn typedArrayTagByte(kind: TypedArrayKind): u8 {
    return switch (kind) {
        .Int8 => 0x01,
        .Uint8 => 0x02,
        .Uint8Clamped => 0x03,
        .Int16 => 0x04,
        .Uint16 => 0x05,
        .Int32 => 0x06,
        .Uint32 => 0x07,
        .Float32 => 0x08,
        .Float64 => 0x09,
        .BigInt64 => 0x0a,
        .BigUint64 => 0x0b,
    };
}

pub fn typedArrayKindFromTag(tag: u8): TypedArrayKind? {
    return switch (tag) {
        0x01 => TypedArrayKind.Int8,
        0x02 => TypedArrayKind.Uint8,
        0x03 => TypedArrayKind.Uint8Clamped,
        0x04 => TypedArrayKind.Int16,
        0x05 => TypedArrayKind.Uint16,
        0x06 => TypedArrayKind.Int32,
        0x07 => TypedArrayKind.Uint32,
        0x08 => TypedArrayKind.Float32,
        0x09 => TypedArrayKind.Float64,
        0x0a => TypedArrayKind.BigInt64,
        0x0b => TypedArrayKind.BigUint64,
        else => null,
    };
}

pub fn typedArrayElementSize(kind: TypedArrayKind): usize {
    return switch (kind) {
        .Int8, .Uint8, .Uint8Clamped => 1,
        .Int16, .Uint16 => 2,
        .Int32, .Uint32, .Float32 => 4,
        .Float64, .BigInt64, .BigUint64 => 8,
    };
}

pub struct TypedArrayData {
    pub kind: TypedArrayKind;
    pub raw_bytes: []const u8;

    pub fn elementCount(): usize {
        const es = typedArrayElementSize(_.kind);
        return _.raw_bytes.len / es;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.raw_bytes.len > 0) unsafe { allocator.free(_.raw_bytes); }
        _.raw_bytes = "";
    }
}

/// Encodes a TypedArray into a msgpackr `Ext` Value (ext_type = `0x74`).
pub fn encodeTypedArrayExt(allocator: std.mem.Allocator, kind: TypedArrayKind, raw_bytes: []const u8): Value! {
    const es = typedArrayElementSize(kind);
    if (raw_bytes.len % es != 0) return MsgpackrError.InvalidExtension;
    let payload = try unsafe { allocator.alloc(u8, 1 + raw_bytes.len) };
    payload[0] = typedArrayTagByte(kind);
    if (raw_bytes.len > 0) {
        @memcpy(payload[1..], raw_bytes);
    }
    return Value.fromExt(TYPED_ARRAY_EXT_TYPE, payload);
}

/// Decodes a msgpackr `Ext` Value (`0x74`) back into `TypedArrayData`.
pub fn decodeTypedArrayExt(allocator: std.mem.Allocator, val: Value): TypedArrayData! {
    if (val.kind != ValueKind.Ext || val.ext_type != TYPED_ARRAY_EXT_TYPE) {
        return MsgpackrError.InvalidExtension;
    }
    if (val.bytes_val.len < 1) return MsgpackrError.InvalidExtension;
    const kind_opt = typedArrayKindFromTag(val.bytes_val[0]);
    if (kind_opt == null) return MsgpackrError.InvalidExtension;
    const kind = kind_opt.?;
    const raw = val.bytes_val[1..];
    const es = typedArrayElementSize(kind);
    if (raw.len % es != 0) return MsgpackrError.InvalidExtension;
    const dup = try unsafe { allocator.dupe(u8, raw) };
    return TypedArrayData { kind: kind, raw_bytes: dup };
}

/// Encodes a float64 slice as a little-endian Float64 TypedArray extension value.
pub fn encodeFloat64Array(allocator: std.mem.Allocator, items: []const f64): Value! {
    let raw = try unsafe { allocator.alloc(u8, items.len * 8) };
    defer { unsafe { allocator.free(raw); } }
    for (i of 0..items.len) {
        const bits: u64 = @bitCast(items[i]);
        putU64BE(raw, i * 8, bits);
    }
    return encodeTypedArrayExt(allocator, TypedArrayKind.Float64, raw);
}

/// Decodes a Float64 TypedArray extension value back into an owned `[]f64`.
pub fn decodeFloat64Array(allocator: std.mem.Allocator, val: Value): ([]f64)! {
    let ta = try decodeTypedArrayExt(allocator, val);
    defer ta.deinit(allocator);
    if (ta.kind != TypedArrayKind.Float64) return MsgpackrError.InvalidExtension;
    const count = ta.elementCount();
    let out = try unsafe { allocator.alloc(f64, count) };
    for (i of 0..count) {
        const bits = try getU64BE(ta.raw_bytes, i * 8);
        out[i] = @bitCast(bits);
    }
    return out;
}

/// Encodes an int32 slice as a big-endian Int32 TypedArray extension value.
pub fn encodeInt32Array(allocator: std.mem.Allocator, items: []const i32): Value! {
    let raw = try unsafe { allocator.alloc(u8, items.len * 4) };
    defer { unsafe { allocator.free(raw); } }
    for (i of 0..items.len) {
        const bits: u32 = @bitCast(items[i]);
        putU32BE(raw, i * 4, bits);
    }
    return encodeTypedArrayExt(allocator, TypedArrayKind.Int32, raw);
}

/// Decodes an Int32 TypedArray extension value back into an owned `[]i32`.
pub fn decodeInt32Array(allocator: std.mem.Allocator, val: Value): ([]i32)! {
    let ta = try decodeTypedArrayExt(allocator, val);
    defer ta.deinit(allocator);
    if (ta.kind != TypedArrayKind.Int32) return MsgpackrError.InvalidExtension;
    const count = ta.elementCount();
    let out = try unsafe { allocator.alloc(i32, count) };
    for (i of 0..count) {
        const bits = try getU32BE(ta.raw_bytes, i * 4);
        out[i] = @bitCast(bits);
    }
    return out;
}

/// Encodes a list of strings into a msgpackr Bundled Strings extension (`0x62`).
/// Layout: [u32 count][for each string: u32 len + utf8 bytes]
pub fn encodeBundledStrings(allocator: std.mem.Allocator, strings: []const []const u8): Value! {
    let total: usize = 4;
    for (i of 0..strings.len) {
        total += 4 + strings[i].len;
    }
    let buf = try unsafe { allocator.alloc(u8, total) };
    putU32BE(buf, 0, @intCast(strings.len));
    let off: usize = 4;
    for (i of 0..strings.len) {
        putU32BE(buf, off, @intCast(strings[i].len));
        off += 4;
        if (strings[i].len > 0) {
            @memcpy(buf[off..off + strings[i].len], strings[i]);
            off += strings[i].len;
        }
    }
    return Value.fromExt(BUNDLED_STRINGS_EXT_TYPE, buf);
}

/// Decodes a msgpackr Bundled Strings extension (`0x62`) into an owned slice of owned strings.
pub fn decodeBundledStrings(allocator: std.mem.Allocator, val: Value): ([][]const u8)! {
    if (val.kind != ValueKind.Ext || val.ext_type != BUNDLED_STRINGS_EXT_TYPE) {
        return MsgpackrError.InvalidExtension;
    }
    const raw = val.bytes_val;
    if (raw.len < 4) return MsgpackrError.UnexpectedEnd;
    const count: usize = try getU32BE(raw, 0);
    let out = try unsafe { allocator.alloc([]const u8, count) };
    let built: usize = 0;
    errdefer {
        for (j of 0..built) unsafe { allocator.free(out[j]); }
        unsafe { allocator.free(out); }
    }
    let off: usize = 4;
    for (i of 0..count) {
        if (off + 4 > raw.len) return MsgpackrError.UnexpectedEnd;
        const slen: usize = try getU32BE(raw, off);
        off += 4;
        if (off + slen > raw.len) return MsgpackrError.UnexpectedEnd;
        out[i] = try unsafe { allocator.dupe(u8, raw[off..off + slen]) };
        off += slen;
        built += 1;
    }
    return out;
}

/// Persists a `StructureTable` to MessagePack bytes (mirrors `saveStructures`).
pub fn serializeStructures(allocator: std.mem.Allocator, table: *const StructureTable): ([]u8)! {
    let outer = try unsafe { allocator.alloc(Value, table.structures.items.len) };
    let built_outer: usize = 0;
    errdefer {
        for (j of 0..built_outer) outer[j].deinit(allocator);
        unsafe { allocator.free(outer); }
    }
    for (i of 0..table.structures.items.len) {
        const rec = &table.structures.items[i];
        let keys_arr = try unsafe { allocator.alloc(Value, rec.keys.items.len) };
        let built_k: usize = 0;
        errdefer {
            for (j of 0..built_k) keys_arr[j].deinit(allocator);
            unsafe { allocator.free(keys_arr); }
        }
        for (k of 0..rec.keys.items.len) {
            keys_arr[k] = Value.fromStr(try unsafe { allocator.dupe(u8, rec.keys.items[k]) });
            built_k += 1;
        }
        outer[i] = Value.fromArray(keys_arr);
        built_outer += 1;
    }
    let root = Value.fromArray(outer);
    defer root.deinit(allocator);

    let p = Packr.init(allocator, Options { use_records: false });
    defer p.deinit();
    return p.pack(root, 0);
}

/// Restores a `StructureTable` from MessagePack bytes (mirrors `getStructures`).
pub fn deserializeStructures(allocator: std.mem.Allocator, data: []const u8, table: *StructureTable): usize! {
    let u = Unpackr.init(allocator, Options { use_records: false });
    defer u.deinit();
    let root = try u.unpack(data);
    defer root.deinit(allocator);

    if (root.kind != ValueKind.Array) return MsgpackrError.InvalidExtension;
    table.clear();

    for (i of 0..root.array_val.len) {
        const item = root.array_val[i];
        if (item.kind != ValueKind.Array) return MsgpackrError.InvalidExtension;
        let keys = try unsafe { allocator.alloc([]const u8, item.array_val.len) };
        defer { unsafe { allocator.free(keys); } }
        for (k of 0..item.array_val.len) {
            if (item.array_val[k].kind != ValueKind.Str) return MsgpackrError.InvalidExtension;
            keys[k] = item.array_val[k].bytes_val;
        }
        try table.registerWithId(@intCast(i), keys, true);
    }
    return root.array_val.len;
}

/// Reference table for structured-clone pointer deduplication (`0x69` / `0x70`).
pub struct RefTable {
    pub allocator: std.mem.Allocator;
    pub refs: std.ArrayList(Value);

    pub static fn init(allocator: std.mem.Allocator): RefTable {
        return RefTable { allocator: allocator, refs: .empty };
    }

    pub fn deinit(*_) {
        for (i of 0.._.refs.items.len) {
            _.refs.items[i].deinit(_.allocator);
        }
        _.refs.deinit(_.allocator);
    }

    pub fn register(*_, val: Value): u32! {
        const id: u32 = @intCast(_.refs.items.len);
        const cloned = try val.clone(_.allocator);
        try _.refs.append(_.allocator, cloned);
        return id;
    }

    pub fn lookup(*_, id: u32): (*const Value)? {
        if (id < _.refs.items.len) return &_.refs.items[id];
        return null;
    }

    pub static fn makeRefPointer(allocator: std.mem.Allocator, id: u32): Value! {
        let buf = try unsafe { allocator.alloc(u8, 4) };
        putU32BE(buf, 0, id);
        return Value.fromExt(REF_EXT_TYPE, buf);
    }

    pub fn resolveRefPointer(*_, val: Value): (*const Value)? {
        if (val.kind != ValueKind.Ext || val.ext_type != REF_EXT_TYPE || val.bytes_val.len != 4) {
            return null;
        }
        const id = getU32BE(val.bytes_val, 0) catch return null;
        return _.lookup(id);
    }
}

/// Returns a human-readable name for any MessagePack lead byte (`0x00..0xff`).
pub fn tokenName(token: u8): []const u8 {
    if (token < 0x80) return "positive-fixint-or-record";
    if (token < 0x90) return "fixmap";
    if (token < 0xa0) return "fixarray";
    if (token < 0xc0) return "fixstr";
    if (token >= 0xe0) return "negative-fixint";
    return switch (token) {
        0xc0 => "nil",
        0xc1 => "c1-reserved",
        0xc2 => "false",
        0xc3 => "true",
        0xc4 => "bin8",
        0xc5 => "bin16",
        0xc6 => "bin32",
        0xc7 => "ext8",
        0xc8 => "ext16",
        0xc9 => "ext32",
        0xca => "float32",
        0xcb => "float64",
        0xcc => "uint8",
        0xcd => "uint16",
        0xce => "uint32",
        0xcf => "uint64",
        0xd0 => "int8",
        0xd1 => "int16",
        0xd2 => "int32",
        0xd3 => "int64",
        0xd4 => "fixext1",
        0xd5 => "fixext2",
        0xd6 => "fixext4",
        0xd7 => "fixext8",
        0xd8 => "fixext16",
        0xd9 => "str8",
        0xda => "str16",
        0xdb => "str32",
        0xdc => "array16",
        0xdd => "array32",
        0xde => "map16",
        0xdf => "map32",
        else => "unknown",
    };
}
