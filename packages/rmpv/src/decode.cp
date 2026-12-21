// MessagePack dynamic decoder for `Value` and zero-copy `ValueRef` (`rmpv::decode`).
// Implements `SliceReader` (zero-copy `BorrowRead`), `readValue`, `readValueWithMaxDepth`,
// `readValueRef`, `readValueRefWithMaxDepth`, strict single-value decoding, and streaming decoding.
// Reuses `cap:bin` big-endian readers.

const std = @import("std");
import { readU16BE, readU32BE, readU64BE } from "cap:bin";
import {
    Marker,
    readI8,
    readI16BE,
    readI32BE,
    readI64BE,
    readF32BE,
    readF64BE,
} from "./marker.cp";
import { Integer } from "./integer.cp";
import { Utf8String, Utf8StringRef } from "./utf8_string.cp";
import { ValueRef, MapEntryRef } from "./value_ref.cp";
import { Value, MapEntry, ExtValue } from "./value.cp";

/// Default maximum nesting depth for `readValue` and `readValueRef` (matches `rmpv` 1024).
pub const DEFAULT_MAX_DEPTH: usize = 1024;

/// Errors returned while decoding a MessagePack stream into `Value` or `ValueRef`.
pub const DecodeError = error{
    /// Unexpected end of input while reading marker byte.
    InvalidMarkerRead,
    /// Unexpected end of input while reading payload data.
    InvalidDataRead,
    /// Encountered reserved MessagePack byte `0xC1`.
    ReservedMarker,
    /// Container nesting exceeded `max_depth`.
    DepthLimitExceeded,
    /// Trailing unconsumed bytes remained when strict decoding was requested.
    TrailingBytes,
    /// Allocator ran out of memory.
    OutOfMemory,
};

/// Zero-copy cursor over an in-memory MessagePack byte slice (`rmpv::decode::value_ref::BorrowRead`).
pub struct SliceReader {
    buf: []const u8,
    pos: usize,

    /// Create a new `SliceReader` positioned at byte 0 of `data`.
    pub static fn init(data: []const u8): SliceReader {
        return SliceReader{ .buf = data, .pos = 0 };
    }

    /// Returns the number of unread bytes remaining.
    pub fn remaining(): usize {
        if (_.pos >= _.buf.len) {
            return 0;
        }
        return _.buf.len - _.pos;
    }

    /// Returns `true` if all bytes have been consumed.
    pub fn isEof(): bool {
        return _.pos >= _.buf.len;
    }

    /// Returns the current byte offset into the input slice.
    pub fn position(): usize {
        return _.pos;
    }

    /// Returns the unread tail slice without advancing.
    pub fn rest(): []const u8 {
        if (_.pos >= _.buf.len) {
            return @as([]u8, &.{});
        }
        return _.buf[_.pos.._.buf.len];
    }

    /// Peek at the next byte without advancing, or `null` at EOF.
    pub fn peekByte(): u8? {
        if (_.pos >= _.buf.len) {
            return null;
        }
        return _.buf[_.pos];
    }

    /// Read and consume one byte, returning `InvalidMarkerRead` at EOF.
    pub fn readMarkerByte(*_): DecodeError!u8 {
        if (_.pos >= _.buf.len) {
            return DecodeError.InvalidMarkerRead;
        }
        const b = _.buf[_.pos];
        _.pos += 1;
        return b;
    }

    /// Read and consume one payload byte, returning `InvalidDataRead` at EOF.
    pub fn readByte(*_): DecodeError!u8 {
        if (_.pos >= _.buf.len) {
            return DecodeError.InvalidDataRead;
        }
        const b = _.buf[_.pos];
        _.pos += 1;
        return b;
    }

    /// Zero-copy borrow of the next `n` bytes from the underlying slice.
    pub fn readExactSlice(*_, n: usize): DecodeError![]const u8 {
        if (n > _.remaining()) {
            return DecodeError.InvalidDataRead;
        }
        const slice = _.buf[_.pos .. _.pos + n];
        _.pos += n;
        return slice;
    }

    /// Read a big-endian `u16` using `cap:bin.readU16BE`.
    pub fn readU16(*_): DecodeError!u16 {
        const v = readU16BE(_.buf, _.pos) ?? return DecodeError.InvalidDataRead;
        _.pos += 2;
        return v;
    }

    /// Read a big-endian `u32` using `cap:bin.readU32BE`.
    pub fn readU32(*_): DecodeError!u32 {
        const v = readU32BE(_.buf, _.pos) ?? return DecodeError.InvalidDataRead;
        _.pos += 4;
        return v;
    }

    /// Read a big-endian `u64` using `cap:bin.readU64BE`.
    pub fn readU64(*_): DecodeError!u64 {
        const v = readU64BE(_.buf, _.pos) ?? return DecodeError.InvalidDataRead;
        _.pos += 8;
        return v;
    }

    /// Read a signed `i8`.
    pub fn readI8Val(*_): DecodeError!i8 {
        const v = readI8(_.buf, _.pos) ?? return DecodeError.InvalidDataRead;
        _.pos += 1;
        return v;
    }

    /// Read a big-endian signed `i16`.
    pub fn readI16(*_): DecodeError!i16 {
        const v = readI16BE(_.buf, _.pos) ?? return DecodeError.InvalidDataRead;
        _.pos += 2;
        return v;
    }

    /// Read a big-endian signed `i32`.
    pub fn readI32(*_): DecodeError!i32 {
        const v = readI32BE(_.buf, _.pos) ?? return DecodeError.InvalidDataRead;
        _.pos += 4;
        return v;
    }

    /// Read a big-endian signed `i64`.
    pub fn readI64(*_): DecodeError!i64 {
        const v = readI64BE(_.buf, _.pos) ?? return DecodeError.InvalidDataRead;
        _.pos += 8;
        return v;
    }

    /// Read a big-endian IEEE 754 `f32`.
    pub fn readF32(*_): DecodeError!f32 {
        const v = readF32BE(_.buf, _.pos) ?? return DecodeError.InvalidDataRead;
        _.pos += 4;
        return v;
    }

    /// Read a big-endian IEEE 754 `f64`.
    pub fn readF64(*_): DecodeError!f64 {
        const v = readF64BE(_.buf, _.pos) ?? return DecodeError.InvalidDataRead;
        _.pos += 8;
        return v;
    }
}

/// Internal helper to read an owned `Utf8String` of `byte_len` bytes.
fn readOwnedString(alloc: std.mem.Allocator, rd: *SliceReader, byte_len: usize): DecodeError!Value {
    const raw = try rd.readExactSlice(byte_len);
    const owned = Utf8String.fromBytes(alloc, raw) catch return DecodeError.OutOfMemory;
    return Value{ .String = owned };
}

/// Internal helper to read an owned `Binary` of `byte_len` bytes.
fn readOwnedBinary(alloc: std.mem.Allocator, rd: *SliceReader, byte_len: usize): DecodeError!Value {
    const raw = try rd.readExactSlice(byte_len);
    const val = Value.fromBinary(alloc, raw) catch return DecodeError.OutOfMemory;
    return val;
}

/// Internal helper to read an owned `Ext` of `byte_len` bytes (preceded by 1-byte type id).
fn readOwnedExt(alloc: std.mem.Allocator, rd: *SliceReader, byte_len: usize): DecodeError!Value {
    const type_id = try rd.readI8Val();
    const raw = try rd.readExactSlice(byte_len);
    const ext = ExtValue.copyFrom(alloc, type_id, raw) catch return DecodeError.OutOfMemory;
    return Value{ .Ext = ext };
}

/// Internal helper to read an owned `Array` of `count` elements with depth guard.
fn readOwnedArray(
    alloc: std.mem.Allocator,
    rd: *SliceReader,
    count: usize,
    max_depth: usize,
): DecodeError!Value {
    if (count == 0) {
        return Value{ .Array = @as([]Value, &.{}) };
    }
    // Guard against bogus lengths claiming more elements than remaining bytes (each element is >= 1 byte).
    if (count > rd.remaining()) {
        return DecodeError.InvalidDataRead;
    }
    let items = unsafe { alloc.alloc(Value, count) } catch return DecodeError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        for (j of 0..built) {
            items[j].deinit(alloc);
        }
        unsafe { alloc.free(items); }
    }
    for (i of 0..count) {
        items[i] = try readValueWithMaxDepth(alloc, rd, max_depth);
        built += 1;
    }
    return Value{ .Array = items };
}

/// Internal helper to read an owned `Map` of `pair_count` key-value pairs with depth guard.
fn readOwnedMap(
    alloc: std.mem.Allocator,
    rd: *SliceReader,
    pair_count: usize,
    max_depth: usize,
): DecodeError!Value {
    if (pair_count == 0) {
        return Value{ .Map = @as([]MapEntry, &.{}) };
    }
    // Each map entry requires at least 2 bytes (key marker + value marker).
    if (pair_count > rd.remaining() / 2) {
        return DecodeError.InvalidDataRead;
    }
    let entries = unsafe { alloc.alloc(MapEntry, pair_count) } catch return DecodeError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        for (j of 0..built) {
            entries[j].key.deinit(alloc);
            entries[j].val.deinit(alloc);
        }
        unsafe { alloc.free(entries); }
    }
    for (i of 0..pair_count) {
        let k = try readValueWithMaxDepth(alloc, rd, max_depth);
        errdefer k.deinit(alloc);
        const v = try readValueWithMaxDepth(alloc, rd, max_depth);
        entries[i] = MapEntry.init(k, v);
        built += 1;
    }
    return Value{ .Map = entries };
}

/// Decode a dynamic owned `Value` from `rd` with an explicit recursion depth limit
/// (`rmpv::decode::read_value_with_max_depth`).
pub fn readValueWithMaxDepth(
    alloc: std.mem.Allocator,
    rd: *SliceReader,
    max_depth: usize,
): DecodeError!Value {
    if (max_depth == 0) {
        return DecodeError.DepthLimitExceeded;
    }
    const lead = try rd.readMarkerByte();
    const marker = Marker.fromU8(lead);
    switch (marker) {
        .Null => return Value.nil(),
        .True => return Value.fromBool(true),
        .False => return Value.fromBool(false),
        .FixPos => |v| return Value.fromU64(v as u64),
        .FixNeg => |v| return Value.fromI64(v as i64),
        .U8 => {
            const v = try rd.readByte();
            return Value.fromU64(v as u64);
        },
        .U16 => {
            const v = try rd.readU16();
            return Value.fromU64(v as u64);
        },
        .U32 => {
            const v = try rd.readU32();
            return Value.fromU64(v as u64);
        },
        .U64 => {
            const v = try rd.readU64();
            return Value.fromU64(v);
        },
        .I8 => {
            const v = try rd.readI8Val();
            return Value.fromI64(v as i64);
        },
        .I16 => {
            const v = try rd.readI16();
            return Value.fromI64(v as i64);
        },
        .I32 => {
            const v = try rd.readI32();
            return Value.fromI64(v as i64);
        },
        .I64 => {
            const v = try rd.readI64();
            return Value.fromI64(v);
        },
        .F32 => {
            const v = try rd.readF32();
            return Value.fromF32(v);
        },
        .F64 => {
            const v = try rd.readF64();
            return Value.fromF64(v);
        },
        .FixStr => |len| return readOwnedString(alloc, rd, len as usize),
        .Str8 => {
            const len = try rd.readByte();
            return readOwnedString(alloc, rd, len as usize);
        },
        .Str16 => {
            const len = try rd.readU16();
            return readOwnedString(alloc, rd, len as usize);
        },
        .Str32 => {
            const len = try rd.readU32();
            return readOwnedString(alloc, rd, len as usize);
        },
        .Bin8 => {
            const len = try rd.readByte();
            return readOwnedBinary(alloc, rd, len as usize);
        },
        .Bin16 => {
            const len = try rd.readU16();
            return readOwnedBinary(alloc, rd, len as usize);
        },
        .Bin32 => {
            const len = try rd.readU32();
            return readOwnedBinary(alloc, rd, len as usize);
        },
        .FixArray => |len| return readOwnedArray(alloc, rd, len as usize, max_depth - 1),
        .Array16 => {
            const len = try rd.readU16();
            return readOwnedArray(alloc, rd, len as usize, max_depth - 1);
        },
        .Array32 => {
            const len = try rd.readU32();
            return readOwnedArray(alloc, rd, len as usize, max_depth - 1);
        },
        .FixMap => |len| return readOwnedMap(alloc, rd, len as usize, max_depth - 1),
        .Map16 => {
            const len = try rd.readU16();
            return readOwnedMap(alloc, rd, len as usize, max_depth - 1);
        },
        .Map32 => {
            const len = try rd.readU32();
            return readOwnedMap(alloc, rd, len as usize, max_depth - 1);
        },
        .FixExt1 => return readOwnedExt(alloc, rd, 1),
        .FixExt2 => return readOwnedExt(alloc, rd, 2),
        .FixExt4 => return readOwnedExt(alloc, rd, 4),
        .FixExt8 => return readOwnedExt(alloc, rd, 8),
        .FixExt16 => return readOwnedExt(alloc, rd, 16),
        .Ext8 => {
            const len = try rd.readByte();
            return readOwnedExt(alloc, rd, len as usize);
        },
        .Ext16 => {
            const len = try rd.readU16();
            return readOwnedExt(alloc, rd, len as usize);
        },
        .Ext32 => {
            const len = try rd.readU32();
            return readOwnedExt(alloc, rd, len as usize);
        },
        .Reserved => return DecodeError.ReservedMarker,
    }
}

/// Decode a dynamic owned `Value` from `rd` with `DEFAULT_MAX_DEPTH` (`rmpv::decode::read_value`).
pub fn readValue(alloc: std.mem.Allocator, rd: *SliceReader): DecodeError!Value {
    return readValueWithMaxDepth(alloc, rd, DEFAULT_MAX_DEPTH);
}

// --- Zero-copy `ValueRef` decoding ---

fn readRefString(rd: *SliceReader, byte_len: usize): DecodeError!ValueRef {
    const raw = try rd.readExactSlice(byte_len);
    return ValueRef{ .String = Utf8StringRef.fromBytes(raw) };
}

fn readRefBinary(rd: *SliceReader, byte_len: usize): DecodeError!ValueRef {
    const raw = try rd.readExactSlice(byte_len);
    return ValueRef.fromBinary(raw);
}

fn readRefExt(rd: *SliceReader, byte_len: usize): DecodeError!ValueRef {
    const type_id = try rd.readI8Val();
    const raw = try rd.readExactSlice(byte_len);
    return ValueRef.fromExt(type_id, raw);
}

fn readRefArray(
    alloc: std.mem.Allocator,
    rd: *SliceReader,
    count: usize,
    max_depth: usize,
): DecodeError!ValueRef {
    if (count == 0) {
        return ValueRef{ .Array = @as([]ValueRef, &.{}) };
    }
    if (count > rd.remaining()) {
        return DecodeError.InvalidDataRead;
    }
    let items = unsafe { alloc.alloc(ValueRef, count) } catch return DecodeError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        for (j of 0..built) {
            items[j].deinit(alloc);
        }
        unsafe { alloc.free(items); }
    }
    for (i of 0..count) {
        items[i] = try readValueRefWithMaxDepth(alloc, rd, max_depth);
        built += 1;
    }
    return ValueRef{ .Array = items };
}

fn readRefMap(
    alloc: std.mem.Allocator,
    rd: *SliceReader,
    pair_count: usize,
    max_depth: usize,
): DecodeError!ValueRef {
    if (pair_count == 0) {
        return ValueRef{ .Map = @as([]MapEntryRef, &.{}) };
    }
    if (pair_count > rd.remaining() / 2) {
        return DecodeError.InvalidDataRead;
    }
    let entries = unsafe { alloc.alloc(MapEntryRef, pair_count) } catch return DecodeError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        for (j of 0..built) {
            entries[j].key.deinit(alloc);
            entries[j].val.deinit(alloc);
        }
        unsafe { alloc.free(entries); }
    }
    for (i of 0..pair_count) {
        let k = try readValueRefWithMaxDepth(alloc, rd, max_depth);
        errdefer k.deinit(alloc);
        const v = try readValueRefWithMaxDepth(alloc, rd, max_depth);
        entries[i] = MapEntryRef.init(k, v);
        built += 1;
    }
    return ValueRef{ .Map = entries };
}

/// Decode a zero-copy `ValueRef` from `rd` with an explicit recursion depth limit
/// (`rmpv::decode::read_value_ref_with_max_depth`).
pub fn readValueRefWithMaxDepth(
    alloc: std.mem.Allocator,
    rd: *SliceReader,
    max_depth: usize,
): DecodeError!ValueRef {
    if (max_depth == 0) {
        return DecodeError.DepthLimitExceeded;
    }
    const lead = try rd.readMarkerByte();
    const marker = Marker.fromU8(lead);
    switch (marker) {
        .Null => return ValueRef.nil(),
        .True => return ValueRef.fromBool(true),
        .False => return ValueRef.fromBool(false),
        .FixPos => |v| return ValueRef.fromU64(v as u64),
        .FixNeg => |v| return ValueRef.fromI64(v as i64),
        .U8 => {
            const v = try rd.readByte();
            return ValueRef.fromU64(v as u64);
        },
        .U16 => {
            const v = try rd.readU16();
            return ValueRef.fromU64(v as u64);
        },
        .U32 => {
            const v = try rd.readU32();
            return ValueRef.fromU64(v as u64);
        },
        .U64 => {
            const v = try rd.readU64();
            return ValueRef.fromU64(v);
        },
        .I8 => {
            const v = try rd.readI8Val();
            return ValueRef.fromI64(v as i64);
        },
        .I16 => {
            const v = try rd.readI16();
            return ValueRef.fromI64(v as i64);
        },
        .I32 => {
            const v = try rd.readI32();
            return ValueRef.fromI64(v as i64);
        },
        .I64 => {
            const v = try rd.readI64();
            return ValueRef.fromI64(v);
        },
        .F32 => {
            const v = try rd.readF32();
            return ValueRef.fromF32(v);
        },
        .F64 => {
            const v = try rd.readF64();
            return ValueRef.fromF64(v);
        },
        .FixStr => |len| return readRefString(rd, len as usize),
        .Str8 => {
            const len = try rd.readByte();
            return readRefString(rd, len as usize);
        },
        .Str16 => {
            const len = try rd.readU16();
            return readRefString(rd, len as usize);
        },
        .Str32 => {
            const len = try rd.readU32();
            return readRefString(rd, len as usize);
        },
        .Bin8 => {
            const len = try rd.readByte();
            return readRefBinary(rd, len as usize);
        },
        .Bin16 => {
            const len = try rd.readU16();
            return readRefBinary(rd, len as usize);
        },
        .Bin32 => {
            const len = try rd.readU32();
            return readRefBinary(rd, len as usize);
        },
        .FixArray => |len| return readRefArray(alloc, rd, len as usize, max_depth - 1),
        .Array16 => {
            const len = try rd.readU16();
            return readRefArray(alloc, rd, len as usize, max_depth - 1);
        },
        .Array32 => {
            const len = try rd.readU32();
            return readRefArray(alloc, rd, len as usize, max_depth - 1);
        },
        .FixMap => |len| return readRefMap(alloc, rd, len as usize, max_depth - 1),
        .Map16 => {
            const len = try rd.readU16();
            return readRefMap(alloc, rd, len as usize, max_depth - 1);
        },
        .Map32 => {
            const len = try rd.readU32();
            return readRefMap(alloc, rd, len as usize, max_depth - 1);
        },
        .FixExt1 => return readRefExt(rd, 1),
        .FixExt2 => return readRefExt(rd, 2),
        .FixExt4 => return readRefExt(rd, 4),
        .FixExt8 => return readRefExt(rd, 8),
        .FixExt16 => return readRefExt(rd, 16),
        .Ext8 => {
            const len = try rd.readByte();
            return readRefExt(rd, len as usize);
        },
        .Ext16 => {
            const len = try rd.readU16();
            return readRefExt(rd, len as usize);
        },
        .Ext32 => {
            const len = try rd.readU32();
            return readRefExt(rd, len as usize);
        },
        .Reserved => return DecodeError.ReservedMarker,
    }
}

/// Decode a zero-copy `ValueRef` from `rd` with `DEFAULT_MAX_DEPTH` (`rmpv::decode::read_value_ref`).
pub fn readValueRef(alloc: std.mem.Allocator, rd: *SliceReader): DecodeError!ValueRef {
    return readValueRefWithMaxDepth(alloc, rd, DEFAULT_MAX_DEPTH);
}

// --- Convenience one-shot & streaming helpers ---

/// Decode a single owned `Value` from `data` (ignores trailing bytes).
pub fn decodeValueFromSlice(alloc: std.mem.Allocator, data: []const u8): DecodeError!Value {
    let rd = SliceReader.init(data);
    return readValue(alloc, &rd);
}

/// Decode a single owned `Value` from `data` and fail with `TrailingBytes` if any bytes remain.
pub fn decodeValueStrict(alloc: std.mem.Allocator, data: []const u8): DecodeError!Value {
    let rd = SliceReader.init(data);
    let val = try readValue(alloc, &rd);
    if (!rd.isEof()) {
        val.deinit(alloc);
        return DecodeError.TrailingBytes;
    }
    return val;
}

/// Decode a single zero-copy `ValueRef` from `data` (ignores trailing bytes).
pub fn decodeValueRefFromSlice(alloc: std.mem.Allocator, data: []const u8): DecodeError!ValueRef {
    let rd = SliceReader.init(data);
    return readValueRef(alloc, &rd);
}

/// Decode a single zero-copy `ValueRef` from `data` and fail with `TrailingBytes` if bytes remain.
pub fn decodeValueRefStrict(alloc: std.mem.Allocator, data: []const u8): DecodeError!ValueRef {
    let rd = SliceReader.init(data);
    let val = try readValueRef(alloc, &rd);
    if (!rd.isEof()) {
        val.deinit(alloc);
        return DecodeError.TrailingBytes;
    }
    return val;
}

/// Streaming multi-value decoder for concatenated MessagePack frames in a byte buffer.
pub struct ValueStreamDecoder {
    reader: SliceReader,
    max_depth: usize,

    pub static fn init(data: []const u8): ValueStreamDecoder {
        return ValueStreamDecoder{
            .reader = SliceReader.init(data),
            .max_depth = DEFAULT_MAX_DEPTH,
        };
    }

    pub static fn initWithMaxDepth(data: []const u8, max_depth: usize): ValueStreamDecoder {
        return ValueStreamDecoder{
            .reader = SliceReader.init(data),
            .max_depth = max_depth,
        };
    }

    pub fn hasMore(): bool {
        return !_.reader.isEof();
    }

    pub fn bytesConsumed(): usize {
        return _.reader.position();
    }

    /// Decode the next owned `Value` in the stream, or `null` when EOF is cleanly reached.
    pub fn nextValue(*_, alloc: std.mem.Allocator): DecodeError!(Value?) {
        if (_.reader.isEof()) {
            return null;
        }
        return try readValueWithMaxDepth(alloc, &_.reader, _.max_depth);
    }

    /// Decode the next zero-copy `ValueRef` in the stream, or `null` when EOF is cleanly reached.
    pub fn nextValueRef(*_, alloc: std.mem.Allocator): DecodeError!(ValueRef?) {
        if (_.reader.isEof()) {
            return null;
        }
        return try readValueRefWithMaxDepth(alloc, &_.reader, _.max_depth);
    }
}
