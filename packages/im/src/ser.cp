// packages/im/src/ser.cp
// Compact binary and JSON-compatible serialization/deserialization helpers for
// `Vector`, `ImHashMap`, `ImHashSet`, `OrdMap`, and `OrdSet`.
// Ported from `im/src/ser.rs`.
const std = @import("std");
import { ImError } from "./config.cp";
import { Vector } from "./vector/mod.cp";
import { ImHashMap } from "./hash/map.cp";
import { ImHashSet } from "./hash/set.cp";
import { OrdMap } from "./ord/map.cp";
import { OrdSet } from "./ord/set.cp";

/// Error set for serialization and deserialization operations.
pub error SerError {
    OutOfMemory,
    UnexpectedEof,
    InvalidFormat,
    BufferTooSmall,
}

/// Simple growable little-endian byte writer used by `im` binary serializers.
pub struct ByteWriter {
    pub buf: std.ArrayListUnmanaged(u8),
    pub allocator: std.mem.Allocator,

    pub static fn new(allocator: std.mem.Allocator): ByteWriter {
        return ByteWriter {
            buf: .empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn writeU8(*_, v: u8): SerError!void {
        _.buf.append(_.allocator, v) catch return SerError.OutOfMemory;
    }

    pub fn writeU64(*_, v: u64): SerError!void {
        let tmp = v;
        let i: usize = 0;
        while (i < 8) {
            _.buf.append(_.allocator, @as(u8, @truncate(tmp & 0xff))) catch return SerError.OutOfMemory;
            tmp >>= 8;
            i += 1;
        }
    }

    pub fn writeI64(*_, v: i64): SerError!void {
        try _.writeU64(@as(u64, @bitCast(v)));
    }

    pub fn writeBytes(*_, bytes: []const u8): SerError!void {
        try _.writeU64(@as(u64, @intCast(bytes.len)));
        _.buf.appendSlice(_.allocator, bytes) catch return SerError.OutOfMemory;
    }
}

/// Simple little-endian byte slice reader used by `im` binary deserializers.
pub struct ByteReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn new(data: []const u8): ByteReader {
        return ByteReader {
            data: data,
            pos: 0,
        };
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn readU8(*_): SerError!u8 {
        if (_.pos >= _.data.len) return SerError.UnexpectedEof;
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    pub fn readU64(*_): SerError!u64 {
        if (_.pos + 8 > _.data.len) return SerError.UnexpectedEof;
        let acc: u64 = 0;
        let i: usize = 0;
        while (i < 8) {
            acc |= (@as(u64, _.data[_.pos + i]) << @as(u6, @intCast(i * 8)));
            i += 1;
        }
        _.pos += 8;
        return acc;
    }

    pub fn readI64(*_): SerError!i64 {
        const u = try _.readU64();
        return @as(i64, @bitCast(u));
    }

    pub fn readBytes(*_): SerError![]const u8 {
        const len_u64 = try _.readU64();
        const len = @as(usize, @intCast(len_u64));
        if (_.pos + len > _.data.len) return SerError.UnexpectedEof;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }
}

/// Serializer/deserializer for `Vector<A>` mirroring `serde::Serialize`/`Deserialize for Vector<A>`.
pub struct VectorSer<A> {
    /// Serialize `vec` into `writer` using element encoder `encode_fn`.
    pub static fn serialize(
        vec: *Vector<A>,
        writer: *ByteWriter,
        encode_fn: fn(*ByteWriter, A): SerError!void,
    ): SerError!void {
        try writer.writeU64(@as(u64, @intCast(vec.len())));
        let it = vec.iter();
        while (ptr := it.next()) {
            try encode_fn(writer, ptr.*);
        }
    }

    /// Deserialize a `Vector<A>` from `reader` using element decoder `decode_fn`.
    pub static fn deserialize(
        allocator: std.mem.Allocator,
        reader: *ByteReader,
        decode_fn: fn(*ByteReader): SerError!A,
    ): SerError!Vector<A> {
        const count = @as(usize, @intCast(try reader.readU64()));
        let out = Vector<A>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            const val = try decode_fn(reader);
            out.pushBack(val) catch return SerError.OutOfMemory;
            i += 1;
        }
        return out;
    }
}

/// Serializer/deserializer for `ImHashMap<K, V>`.
pub struct HashMapSer<K, V> {
    /// Serialize `map` into `writer` using key/value encoders.
    pub static fn serialize(
        map: *const ImHashMap<K, V>,
        writer: *ByteWriter,
        encode_k: fn(*ByteWriter, K): SerError!void,
        encode_v: fn(*ByteWriter, V): SerError!void,
    ): SerError!void {
        try writer.writeU64(@as(u64, @intCast(map.len())));
        let it = map.iter();
        while (kv := it.next()) {
            try encode_k(writer, kv.key);
            try encode_v(writer, kv.value);
        }
    }

    /// Deserialize a `ImHashMap<K, V>` from `reader`.
    pub static fn deserialize(
        allocator: std.mem.Allocator,
        reader: *ByteReader,
        decode_k: fn(*ByteReader): SerError!K,
        decode_v: fn(*ByteReader): SerError!V,
    ): SerError!ImHashMap<K, V> {
        const count = @as(usize, @intCast(try reader.readU64()));
        let out = ImHashMap<K, V>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            const k = try decode_k(reader);
            const v = try decode_v(reader);
            * = out.insert(k, v);
            i += 1;
        }
        return out;
    }
}

/// Serializer/deserializer for `ImHashSet<A>`.
pub struct HashSetSer<A> {
    pub static fn serialize(
        set: *const ImHashSet<A>,
        writer: *ByteWriter,
        encode_fn: fn(*ByteWriter, A): SerError!void,
    ): SerError!void {
        try writer.writeU64(@as(u64, @intCast(set.len())));
        let it = set.iter();
        while (ptr := it.next()) {
            try encode_fn(writer, ptr.*);
        }
    }

    pub static fn deserialize(
        allocator: std.mem.Allocator,
        reader: *ByteReader,
        decode_fn: fn(*ByteReader): SerError!A,
    ): SerError!ImHashSet<A> {
        const count = @as(usize, @intCast(try reader.readU64()));
        let out = ImHashSet<A>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            const v = try decode_fn(reader);
            * = out.insert(v);
            i += 1;
        }
        return out;
    }
}

/// Serializer/deserializer for `OrdMap<K, V>`.
pub struct OrdMapSer<K, V> {
    pub static fn serialize(
        map: *const OrdMap<K, V>,
        writer: *ByteWriter,
        encode_k: fn(*ByteWriter, K): SerError!void,
        encode_v: fn(*ByteWriter, V): SerError!void,
    ): SerError!void {
        try writer.writeU64(@as(u64, @intCast(map.len())));
        let it = map.iter();
        while (kv := it.next()) {
            try encode_k(writer, kv.key);
            try encode_v(writer, kv.value);
        }
    }

    pub static fn deserialize(
        allocator: std.mem.Allocator,
        reader: *ByteReader,
        decode_k: fn(*ByteReader): SerError!K,
        decode_v: fn(*ByteReader): SerError!V,
    ): SerError!OrdMap<K, V> {
        const count = @as(usize, @intCast(try reader.readU64()));
        let out = OrdMap<K, V>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            const k = try decode_k(reader);
            const v = try decode_v(reader);
            * = out.insert(k, v);
            i += 1;
        }
        return out;
    }
}

/// Serializer/deserializer for `OrdSet<A>`.
pub struct OrdSetSer<A> {
    pub static fn serialize(
        set: *const OrdSet<A>,
        writer: *ByteWriter,
        encode_fn: fn(*ByteWriter, A): SerError!void,
    ): SerError!void {
        try writer.writeU64(@as(u64, @intCast(set.len())));
        let it = set.iter();
        while (ptr := it.next()) {
            try encode_fn(writer, ptr.*);
        }
    }

    pub static fn deserialize(
        allocator: std.mem.Allocator,
        reader: *ByteReader,
        decode_fn: fn(*ByteReader): SerError!A,
    ): SerError!OrdSet<A> {
        const count = @as(usize, @intCast(try reader.readU64()));
        let out = OrdSet<A>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            const v = try decode_fn(reader);
            * = out.insert(v);
            i += 1;
        }
        return out;
    }
}
