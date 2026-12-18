// Codec implementations for unsigned integer primitives, fixed byte arrays, Option<T>, tuples, and UTF-8 strings.
// Ported 1:1 from Rust `tls_codec` 0.5.0 (`src/primitives.rs`, `src/arrays.rs`, `src/string.rs`).
const std = @import("std");
import {
    TlsError,
    U8Result,
    U16Result,
    U32Result,
    U64Result,
    UsizeResult,
    BytesResult,
    ByteReader,
    DecodedPair,
    TlsResult,
    TlsBytesResult,
    checkedAllocLen,
} from "./core_types.cp";
import { ContentLength, vlenReadLength, vlenWriteLength } from "./varint.cp";

// ============================================================================
// Unsigned integer primitives: u8, u16, u32, u64
// ============================================================================

/// Serialized length of `u8` (1 byte).
pub fn u8SerializedLen(): usize {
    return 1;
}

/// Serialize `u8` to `writer`.
pub fn serializeU8(alloc: std.mem.Allocator, value: u8, writer: *std.ArrayList(u8)): UsizeResult {
    writer.append(alloc, value) catch {
        return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
    };
    return UsizeResult { ok: 1 };
}

/// Serialize `u8` into a newly allocated byte list.
pub fn serializeU8Bytes(alloc: std.mem.Allocator, value: u8): BytesResult {
    let out: std.ArrayList(u8) = .empty;
    out.append(alloc, value) catch {
        out.deinit(alloc);
        return BytesResult { err: TlsError { EncodingError: "out of memory" } };
    };
    return BytesResult { ok: out };
}

/// Deserialize `u8` from `reader`.
pub fn deserializeU8(reader: *ByteReader): U8Result {
    return reader.readByte();
}

/// Deserialize `u8` from a byte slice, returning value and remainder.
pub fn deserializeU8Bytes(bytes: []const u8): TlsBytesResult(u8) {
    const Res = TlsBytesResult(u8);
    const Pair = DecodedPair(u8);
    if (bytes.len < 1) {
        return Res { err: TlsError { EndOfStream: {} } };
    }
    return Res {
        ok: Pair {
            value: bytes[0],
            remainder: bytes[1..],
        },
    };
}

/// Serialized length of `u16` (2 bytes).
pub fn u16SerializedLen(): usize {
    return 2;
}

/// Serialize `u16` (big-endian) to `writer`.
pub fn serializeU16(alloc: std.mem.Allocator, value: u16, writer: *std.ArrayList(u8)): UsizeResult {
    const buf: [2]u8 = [
        @as(u8, @intCast((value >> 8) & 0xFF)),
        @as(u8, @intCast(value & 0xFF)),
    ];
    writer.appendSlice(alloc, &buf) catch {
        return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
    };
    return UsizeResult { ok: 2 };
}

/// Serialize `u16` (big-endian) into a newly allocated byte list.
pub fn serializeU16Bytes(alloc: std.mem.Allocator, value: u16): BytesResult {
    let out: std.ArrayList(u8) = .empty;
    switch (serializeU16(alloc, value, &out)) {
        .ok => |_| return BytesResult { ok: out },
        .err => |e| {
            out.deinit(alloc);
            return BytesResult { err: e };
        },
    }
}

/// Deserialize `u16` (big-endian) from `reader`.
pub fn deserializeU16(reader: *ByteReader): U16Result {
    let buf: [2]u8 = [0, 0];
    const e = reader.readExact(&buf);
    if (e != null) {
        return U16Result { err: e.? };
    }
    return U16Result { ok: (@as(u16, buf[0]) << 8) | @as(u16, buf[1]) };
}

/// Deserialize `u16` (big-endian) from a byte slice, returning value and remainder.
pub fn deserializeU16Bytes(bytes: []const u8): TlsBytesResult(u16) {
    const Res = TlsBytesResult(u16);
    const Pair = DecodedPair(u16);
    if (bytes.len < 2) {
        return Res { err: TlsError { EndOfStream: {} } };
    }
    const val: u16 = (@as(u16, bytes[0]) << 8) | @as(u16, bytes[1]);
    return Res {
        ok: Pair {
            value: val,
            remainder: bytes[2..],
        },
    };
}

/// Serialized length of `u32` (4 bytes).
pub fn u32SerializedLen(): usize {
    return 4;
}

/// Serialize `u32` (big-endian) to `writer`.
pub fn serializeU32(alloc: std.mem.Allocator, value: u32, writer: *std.ArrayList(u8)): UsizeResult {
    const buf: [4]u8 = [
        @as(u8, @intCast((value >> 24) & 0xFF)),
        @as(u8, @intCast((value >> 16) & 0xFF)),
        @as(u8, @intCast((value >> 8) & 0xFF)),
        @as(u8, @intCast(value & 0xFF)),
    ];
    writer.appendSlice(alloc, &buf) catch {
        return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
    };
    return UsizeResult { ok: 4 };
}

/// Serialize `u32` (big-endian) into a newly allocated byte list.
pub fn serializeU32Bytes(alloc: std.mem.Allocator, value: u32): BytesResult {
    let out: std.ArrayList(u8) = .empty;
    switch (serializeU32(alloc, value, &out)) {
        .ok => |_| return BytesResult { ok: out },
        .err => |e| {
            out.deinit(alloc);
            return BytesResult { err: e };
        },
    }
}

/// Deserialize `u32` (big-endian) from `reader`.
pub fn deserializeU32(reader: *ByteReader): U32Result {
    let buf: [4]u8 = [0, 0, 0, 0];
    const e = reader.readExact(&buf);
    if (e != null) {
        return U32Result { err: e.? };
    }
    const val: u32 = (@as(u32, buf[0]) << 24)
        | (@as(u32, buf[1]) << 16)
        | (@as(u32, buf[2]) << 8)
        | @as(u32, buf[3]);
    return U32Result { ok: val };
}

/// Deserialize `u32` (big-endian) from a byte slice, returning value and remainder.
pub fn deserializeU32Bytes(bytes: []const u8): TlsBytesResult(u32) {
    const Res = TlsBytesResult(u32);
    const Pair = DecodedPair(u32);
    if (bytes.len < 4) {
        return Res { err: TlsError { EndOfStream: {} } };
    }
    const val: u32 = (@as(u32, bytes[0]) << 24)
        | (@as(u32, bytes[1]) << 16)
        | (@as(u32, bytes[2]) << 8)
        | @as(u32, bytes[3]);
    return Res {
        ok: Pair {
            value: val,
            remainder: bytes[4..],
        },
    };
}

/// Serialized length of `u64` (8 bytes).
pub fn u64SerializedLen(): usize {
    return 8;
}

/// Serialize `u64` (big-endian) to `writer`.
pub fn serializeU64(alloc: std.mem.Allocator, value: u64, writer: *std.ArrayList(u8)): UsizeResult {
    const buf: [8]u8 = [
        @as(u8, @intCast((value >> 56) & 0xFF)),
        @as(u8, @intCast((value >> 48) & 0xFF)),
        @as(u8, @intCast((value >> 40) & 0xFF)),
        @as(u8, @intCast((value >> 32) & 0xFF)),
        @as(u8, @intCast((value >> 24) & 0xFF)),
        @as(u8, @intCast((value >> 16) & 0xFF)),
        @as(u8, @intCast((value >> 8) & 0xFF)),
        @as(u8, @intCast(value & 0xFF)),
    ];
    writer.appendSlice(alloc, &buf) catch {
        return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
    };
    return UsizeResult { ok: 8 };
}

/// Serialize `u64` (big-endian) into a newly allocated byte list.
pub fn serializeU64Bytes(alloc: std.mem.Allocator, value: u64): BytesResult {
    let out: std.ArrayList(u8) = .empty;
    switch (serializeU64(alloc, value, &out)) {
        .ok => |_| return BytesResult { ok: out },
        .err => |e| {
            out.deinit(alloc);
            return BytesResult { err: e };
        },
    }
}

/// Deserialize `u64` (big-endian) from `reader`.
pub fn deserializeU64(reader: *ByteReader): U64Result {
    let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const e = reader.readExact(&buf);
    if (e != null) {
        return U64Result { err: e.? };
    }
    let val: u64 = 0;
    let i: usize = 0;
    while (i < 8) {
        val = (val << 8) | @as(u64, buf[i]);
        i += 1;
    }
    return U64Result { ok: val };
}

/// Deserialize `u64` (big-endian) from a byte slice, returning value and remainder.
pub fn deserializeU64Bytes(bytes: []const u8): TlsBytesResult(u64) {
    const Res = TlsBytesResult(u64);
    const Pair = DecodedPair(u64);
    if (bytes.len < 8) {
        return Res { err: TlsError { EndOfStream: {} } };
    }
    let val: u64 = 0;
    let i: usize = 0;
    while (i < 8) {
        val = (val << 8) | @as(u64, bytes[i]);
        i += 1;
    }
    return Res {
        ok: Pair {
            value: val,
            remainder: bytes[8..],
        },
    };
}

// ============================================================================
// Fixed-size byte arrays `[LEN]u8` (`src/arrays.rs`)
// ============================================================================

/// Serialized length of a fixed-size byte array `[LEN]u8`.
pub fn arraySerializedLen(comptime LEN: usize): usize {
    return LEN;
}

/// Serialize a fixed-size byte array `[LEN]u8` to `writer`.
pub fn serializeArray(comptime LEN: usize, alloc: std.mem.Allocator, arr: [LEN]u8, writer: *std.ArrayList(u8)): UsizeResult {
    writer.appendSlice(alloc, &arr) catch {
        return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
    };
    return UsizeResult { ok: LEN };
}

/// Serialize a fixed-size byte array `[LEN]u8` into a newly allocated byte list.
pub fn serializeArrayBytes(comptime LEN: usize, alloc: std.mem.Allocator, arr: [LEN]u8): BytesResult {
    let out: std.ArrayList(u8) = .empty;
    out.appendSlice(alloc, &arr) catch {
        out.deinit(alloc);
        return BytesResult { err: TlsError { EncodingError: "out of memory" } };
    };
    return BytesResult { ok: out };
}

/// Deserialize a fixed-size byte array `[LEN]u8` from `reader`.
pub fn deserializeArray(comptime LEN: usize, reader: *ByteReader): TlsResult([LEN]u8) {
    const Res = TlsResult([LEN]u8);
    let out: [LEN]u8 = [0; LEN];
    const e = reader.readExact(&out);
    if (e != null) {
        return Res { err: e.? };
    }
    return Res { ok: out };
}

/// Deserialize a fixed-size byte array `[LEN]u8` from a byte slice, returning array and remainder.
pub fn deserializeArrayBytes(comptime LEN: usize, bytes: []const u8): TlsBytesResult([LEN]u8) {
    const Res = TlsBytesResult([LEN]u8);
    const Pair = DecodedPair([LEN]u8);
    if (bytes.len < LEN) {
        return Res { err: TlsError { EndOfStream: {} } };
    }
    let out: [LEN]u8 = [0; LEN];
    let i: usize = 0;
    while (i < LEN) {
        out[i] = bytes[i];
        i += 1;
    }
    return Res {
        ok: Pair {
            value: out,
            remainder: bytes[LEN..],
        },
    };
}

// ============================================================================
// Optional values `Option<T>` (`src/primitives.rs`)
// ============================================================================

/// Serialized length of an optional value (1 tag byte + payload length if present).
pub fn optionSerializedLen(comptime T: type, value: T?, elem_len: fn (T): usize): usize {
    if (value == null) {
        return 1;
    }
    return 1 + elem_len(value.?);
}

/// Serialize an optional value (0 for `null`, 1 + payload for non-null) to `writer`.
pub fn serializeOption(
    comptime T: type,
    alloc: std.mem.Allocator,
    value: T?,
    writer: *std.ArrayList(u8),
    elem_ser: fn (std.mem.Allocator, T, *std.ArrayList(u8)): UsizeResult,
): UsizeResult {
    if (value == null) {
        writer.append(alloc, 0) catch {
            return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
        };
        return UsizeResult { ok: 1 };
    }
    writer.append(alloc, 1) catch {
        return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
    };
    switch (elem_ser(alloc, value.?, writer)) {
        .ok => |n| return UsizeResult { ok: n + 1 },
        .err => |e| return UsizeResult { err: e },
    }
}

/// Deserialize an optional value from `reader` (tag 0 => `null`, tag 1 => `T`, else `DecodingError`).
pub fn deserializeOption(
    comptime T: type,
    reader: *ByteReader,
    elem_deser: fn (*ByteReader): TlsResult(T),
): TlsResult(T?) {
    const Res = TlsResult(T?);
    let tag: u8 = 0;
    switch (reader.readByte()) {
        .ok => |b| tag = b,
        .err => |e| return Res { err: e },
    }
    if (tag == 0) {
        return Res { ok: null };
    }
    if (tag == 1) {
        switch (elem_deser(reader)) {
            .ok => |v| return Res { ok: v },
            .err => |e| return Res { err: e },
        }
    }
    return Res {
        err: TlsError { DecodingError: "Trying to decode Option<T> with invalid tag; must be 0 or 1." },
    };
}

/// Deserialize an optional value from a byte slice, returning optional value and remainder.
pub fn deserializeOptionBytes(
    comptime T: type,
    bytes: []const u8,
    elem_deser: fn ([]const u8): TlsBytesResult(T),
): TlsBytesResult(T?) {
    const Res = TlsBytesResult(T?);
    const Pair = DecodedPair(T?);
    if (bytes.len < 1) {
        return Res { err: TlsError { EndOfStream: {} } };
    }
    const tag = bytes[0];
    const rem = bytes[1..];
    if (tag == 0) {
        return Res {
            ok: Pair {
                value: null,
                remainder: rem,
            },
        };
    }
    if (tag == 1) {
        switch (elem_deser(rem)) {
            .ok => |pair| return Res {
                ok: Pair {
                    value: pair.value,
                    remainder: pair.remainder,
                },
            },
            .err => |e| return Res { err: e },
        }
    }
    return Res {
        err: TlsError { DecodingError: "Trying to decode Option<T> with invalid tag; must be 0 or 1." },
    };
}

// ============================================================================
// UTF-8 String codec (`src/string.rs`)
// ============================================================================

/// Serialized length of a UTF-8 string encoded as a QUIC variable-length byte vector.
pub fn stringSerializedLen(s: []const u8): usize {
    const content_len = s.len;
    switch (ContentLength.fromUsize(content_len)) {
        .ok => |cl| return content_len + cl.tlsSerializedLen(),
        .err => |_| return content_len,
    }
}

/// Serialize a UTF-8 string slice to `writer` using QUIC varint length prefix.
pub fn serializeString(alloc: std.mem.Allocator, s: []const u8, writer: *std.ArrayList(u8)): UsizeResult {
    let len_len: usize = 0;
    switch (vlenWriteLength(alloc, writer, s.len)) {
        .ok => |n| len_len = n,
        .err => |e| return UsizeResult { err: e },
    }
    writer.appendSlice(alloc, s) catch {
        return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
    };
    return UsizeResult { ok: len_len + s.len };
}

/// Serialize a UTF-8 string slice into a newly allocated byte list.
pub fn serializeStringBytes(alloc: std.mem.Allocator, s: []const u8): BytesResult {
    let cl_len: usize = 0;
    switch (ContentLength.fromUsize(s.len)) {
        .ok => |cl| cl_len = cl.tlsSerializedLen(),
        .err => |e| return BytesResult { err: e },
    }
    switch (checkedAllocLen(s.len, cl_len)) {
        .ok => |_| {},
        .err => |e| return BytesResult { err: e },
    }
    let out: std.ArrayList(u8) = .empty;
    switch (serializeString(alloc, s, &out)) {
        .ok => |_| return BytesResult { ok: out },
        .err => |e| {
            out.deinit(alloc);
            return BytesResult { err: e };
        },
    }
}

/// Deserialize a UTF-8 string from `reader` into an owned `std.ArrayList(u8)`.
pub fn deserializeString(alloc: std.mem.Allocator, reader: *ByteReader): BytesResult {
    let length: usize = 0;
    switch (vlenReadLength(reader)) {
        .ok => |vr| length = vr.length,
        .err => |e| return BytesResult { err: e },
    }
    if (reader.remaining() < length) {
        return BytesResult { err: TlsError { EndOfStream: {} } };
    }
    const slice = reader.data[reader.pos..(reader.pos + length)];
    if (!std.unicode.utf8ValidateSlice(slice)) {
        return BytesResult { err: TlsError { DecodingError: "invalid utf8" } };
    }
    let out: std.ArrayList(u8) = .empty;
    out.appendSlice(alloc, slice) catch {
        out.deinit(alloc);
        return BytesResult { err: TlsError { DecodingError: "out of memory" } };
    };
    reader.pos += length;
    return BytesResult { ok: out };
}

/// Deserialize a UTF-8 string from a byte slice, returning the owned string buffer and remaining slice.
pub fn deserializeStringBytes(alloc: std.mem.Allocator, bytes: []const u8): TlsBytesResult(std.ArrayList(u8)) {
    const Res = TlsBytesResult(std.ArrayList(u8));
    const Pair = DecodedPair(std.ArrayList(u8));
    let reader = ByteReader.new(bytes);
    switch (deserializeString(alloc, &reader)) {
        .ok => |buf| return Res {
            ok: Pair {
                value: buf,
                remainder: reader.rest(),
            },
        },
        .err => |e| return Res { err: e },
    }
}

/// Deserialize a UTF-8 string from a byte slice, requiring all bytes to be consumed.
pub fn deserializeStringExact(alloc: std.mem.Allocator, bytes: []const u8): BytesResult {
    switch (deserializeStringBytes(alloc, bytes)) {
        .ok => |*pair| {
            if (pair.remainder.len != 0) {
                let val = pair.value;
            val.deinit(alloc);
                return BytesResult { err: TlsError { TrailingData: {} } };
            }
            return BytesResult { ok: pair.value };
        },
        .err => |e| return BytesResult { err: e },
    }
}
