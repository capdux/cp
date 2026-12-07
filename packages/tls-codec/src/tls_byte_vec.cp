// Fixed-width length-prefixed TLS byte vectors and byte slices:
// TlsByteVecU8, TlsByteVecU16, TlsByteVecU24, TlsByteVecU32,
// TlsByteSliceU8, TlsByteSliceU16, TlsByteSliceU24, TlsByteSliceU32.
// Ported 1:1 from Rust `tls_codec` 0.5.0 (`src/tls_vec.rs`).
const std = @import("std");
import {
    TlsError,
    U24,
    UsizeResult,
    BytesResult,
    ByteReader,
    DecodedPair,
    TlsResult,
    TlsBytesResult,
    checkedLenAdd,
    checkedAllocLen,
    readBytesBounded,
} from "./core_types.cp";
import {
    serializeU8,
    deserializeU8,
    deserializeU8Bytes,
    serializeU16,
    deserializeU16,
    deserializeU16Bytes,
    serializeU32,
    deserializeU32,
    deserializeU32Bytes,
} from "./primitives.cp";

/// Maximum payload length for each TLS fixed-width length prefix.
pub const MAX_LEN_U8: usize = 0xFF;
pub const MAX_LEN_U16: usize = 0xFFFF;
pub const MAX_LEN_U24: usize = 0xFFFFFF;
pub const MAX_LEN_U32: usize = 0xFFFFFFFF;

/// Write a fixed-width big-endian length prefix (`1`, `2`, `3`, or `4` bytes) to `writer`.
pub fn writeFixedLenPrefix(
    alloc: std.mem.Allocator,
    len_bytes: usize,
    payload_len: usize,
    writer: *std.ArrayList(u8),
): UsizeResult {
    if (len_bytes == 1) {
        if (payload_len > MAX_LEN_U8) {
            return UsizeResult { err: TlsError { InvalidVectorLength: {} } };
        }
        return serializeU8(alloc, @as(u8, @intCast(payload_len)), writer);
    } else if (len_bytes == 2) {
        if (payload_len > MAX_LEN_U16) {
            return UsizeResult { err: TlsError { InvalidVectorLength: {} } };
        }
        return serializeU16(alloc, @as(u16, @intCast(payload_len)), writer);
    } else if (len_bytes == 3) {
        if (payload_len > MAX_LEN_U24) {
            return UsizeResult { err: TlsError { InvalidVectorLength: {} } };
        }
        switch (U24.tryFromUsize(payload_len)) {
            .ok => |v| return v.tlsSerialize(alloc, writer),
            .err => |e| return UsizeResult { err: e },
        }
    } else if (len_bytes == 4) {
        if (payload_len > MAX_LEN_U32) {
            return UsizeResult { err: TlsError { InvalidVectorLength: {} } };
        }
        return serializeU32(alloc, @as(u32, @intCast(payload_len)), writer);
    }
    return UsizeResult { err: TlsError { LibraryError: {} } };
}

/// Read a fixed-width big-endian length prefix (`1`, `2`, `3`, or `4` bytes) from `reader`.
pub fn readFixedLenPrefix(len_bytes: usize, reader: *ByteReader): UsizeResult {
    if (len_bytes == 1) {
        switch (deserializeU8(reader)) {
            .ok => |v| return UsizeResult { ok: @as(usize, @intCast(v)) },
            .err => |e| return UsizeResult { err: e },
        }
    } else if (len_bytes == 2) {
        switch (deserializeU16(reader)) {
            .ok => |v| return UsizeResult { ok: @as(usize, @intCast(v)) },
            .err => |e| return UsizeResult { err: e },
        }
    } else if (len_bytes == 3) {
        switch (U24.tlsDeserialize(reader)) {
            .ok => |v| return UsizeResult { ok: v.toUsize() },
            .err => |e| return UsizeResult { err: e },
        }
    } else if (len_bytes == 4) {
        switch (deserializeU32(reader)) {
            .ok => |v| return UsizeResult { ok: @as(usize, @intCast(v)) },
            .err => |e| return UsizeResult { err: e },
        }
    }
    return UsizeResult { err: TlsError { LibraryError: {} } };
}

/// Read a fixed-width big-endian length prefix from a byte slice, returning `(len, remainder)`.
pub fn readFixedLenPrefixBytes(len_bytes: usize, bytes: []const u8): TlsBytesResult(usize) {
    const Res = TlsBytesResult(usize);
    const Pair = DecodedPair(usize);
    if (len_bytes == 1) {
        switch (deserializeU8Bytes(bytes)) {
            .ok => |p| return Res { ok: Pair { value: @as(usize, @intCast(p.value)), remainder: p.remainder } },
            .err => |e| return Res { err: e },
        }
    } else if (len_bytes == 2) {
        switch (deserializeU16Bytes(bytes)) {
            .ok => |p| return Res { ok: Pair { value: @as(usize, @intCast(p.value)), remainder: p.remainder } },
            .err => |e| return Res { err: e },
        }
    } else if (len_bytes == 3) {
        switch (U24.tlsDeserializeBytes(bytes)) {
            .ok => |p| return Res { ok: Pair { value: p.value.toUsize(), remainder: p.remainder } },
            .err => |e| return Res { err: e },
        }
    } else if (len_bytes == 4) {
        switch (deserializeU32Bytes(bytes)) {
            .ok => |p| return Res { ok: Pair { value: @as(usize, @intCast(p.value)), remainder: p.remainder } },
            .err => |e| return Res { err: e },
        }
    }
    return Res { err: TlsError { LibraryError: {} } };
}

/// Serialize a byte slice with a fixed-width length prefix (`len_bytes` in 1..=4) to `writer`.
fn serializeFixedBytesTo(
    alloc: std.mem.Allocator,
    len_bytes: usize,
    payload: []const u8,
    writer: *std.ArrayList(u8),
): UsizeResult {
    let total_len: usize = 0;
    switch (checkedLenAdd(payload.len, len_bytes)) {
        .ok => |n| total_len = n,
        .err => |e| return UsizeResult { err: e },
    }
    let written: usize = 0;
    switch (writeFixedLenPrefix(alloc, len_bytes, payload.len, writer)) {
        .ok => |n| written = n,
        .err => |e| return UsizeResult { err: e },
    }
    writer.appendSlice(alloc, payload) catch {
        return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
    };
    written += payload.len;
    if (written != total_len) {
        return UsizeResult { err: TlsError { EncodingError: "written byte count mismatch" } };
    }
    return UsizeResult { ok: written };
}

/// Serialize a byte slice with a fixed-width length prefix into a new byte list.
fn serializeFixedBytesOwned(alloc: std.mem.Allocator, len_bytes: usize, payload: []const u8): BytesResult {
    let total_len: usize = 0;
    switch (checkedAllocLen(payload.len, len_bytes)) {
        .ok => |n| total_len = n,
        .err => |e| return BytesResult { err: e },
    }
    let out: std.ArrayList(u8) = .empty;
    out.ensureTotalCapacity(alloc, total_len) catch {
        return BytesResult { err: TlsError { EncodingError: "out of memory" } };
    };
    switch (serializeFixedBytesTo(alloc, len_bytes, payload, &out)) {
        .ok => |_| return BytesResult { ok: out },
        .err => |e| {
            out.deinit(alloc);
            return BytesResult { err: e };
        },
    }
}

/// Deserialize a byte payload with a fixed-width length prefix from a `ByteReader`.
fn deserializeFixedBytesReader(alloc: std.mem.Allocator, len_bytes: usize, reader: *ByteReader): BytesResult {
    let payload_len: usize = 0;
    switch (readFixedLenPrefix(len_bytes, reader)) {
        .ok => |n| payload_len = n,
        .err => |e| return BytesResult { err: e },
    }
    return readBytesBounded(alloc, reader, payload_len);
}

/// Deserialize a byte payload with a fixed-width length prefix from a byte slice.
fn deserializeFixedBytesSlice(
    alloc: std.mem.Allocator,
    len_bytes: usize,
    bytes: []const u8,
): TlsBytesResult(std.ArrayList(u8)) {
    const Res = TlsBytesResult(std.ArrayList(u8));
    const Pair = DecodedPair(std.ArrayList(u8));
    let payload_len: usize = 0;
    let rem: []const u8 = bytes;
    switch (readFixedLenPrefixBytes(len_bytes, bytes)) {
        .ok => |p| {
            payload_len = p.value;
            rem = p.remainder;
        },
        .err => |e| return Res { err: e },
    }
    if (rem.len < payload_len) {
        return Res { err: TlsError { EndOfStream: {} } };
    }
    let out: std.ArrayList(u8) = .empty;
    out.appendSlice(alloc, rem[0..payload_len]) catch {
        out.deinit(alloc);
        return Res { err: TlsError { DecodingError: "out of memory" } };
    };
    return Res {
        ok: Pair {
            value: out,
            remainder: rem[payload_len..],
        },
    };
}

/// Generic factory for `TlsByteVecU8`, `TlsByteVecU16`, `TlsByteVecU24`, `TlsByteVecU32`.
pub fn TlsByteVec(comptime LEN_BYTES: usize): type {
    return struct {
        const Self = @This();
        pub vec: std.ArrayList(u8),

        /// Create a new `TlsByteVec` from an owned byte list.
        pub static fn new(vec: std.ArrayList(u8)): Self {
            return Self { vec: vec };
        }

        /// Create an empty `TlsByteVec`.
        pub static fn empty(): Self {
            return Self { vec: .empty };
        }

        /// Create a new `TlsByteVec` by copying `slice`.
        pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const u8): !Self {
            let buf: std.ArrayList(u8) = .empty;
            errdefer buf.deinit(alloc);
            try buf.appendSlice(alloc, slice);
            return Self { vec: buf };
        }

        /// Release memory held by this vector.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.vec.deinit(alloc);
        }

        /// Get the number of bytes in the vector.
        pub fn len(): usize {
            return _.vec.items.len;
        }

        /// Get a read-only slice of the raw bytes.
        pub fn asSlice(): []const u8 {
            return _.vec.items;
        }

        /// Check if the vector is empty.
        pub fn isEmpty(): bool {
            return _.vec.items.len == 0;
        }

        /// Consume and return the underlying byte list.
        pub fn intoVec(*_): std.ArrayList(u8) {
            const res = _.vec;
            _.vec = .empty;
            return res;
        }

        /// Append a byte to the vector.
        pub fn push(*_, alloc: std.mem.Allocator, value: u8): !void {
            try _.vec.append(alloc, value);
        }

        /// Remove and return the last byte, or `null` if empty.
        pub fn pop(*_): u8? {
            if (_.vec.items.len == 0) {
                return null;
            }
            const val = _.vec.items[_.vec.items.len - 1];
            _.vec.items.len -= 1;
            return val;
        }

        /// Remove and return the byte at `index`, preserving order.
        pub fn remove(*_, idx: usize): u8 {
            return _.vec.orderedRemove(idx);
        }

        /// Return the byte at `idx`, or `null` if out of bounds.
        pub fn get(idx: usize): u8? {
            if (idx >= _.vec.items.len) {
                return null;
            }
            return _.vec.items[idx];
        }

        /// Get the number of bytes used for the length encoding prefix.
        pub static fn lenLen(): usize {
            return LEN_BYTES;
        }

        /// Return `true` if equal to `other`.
        pub fn eql(other: Self): bool {
            return std.mem.eql(u8, _.vec.items, other.vec.items);
        }

        /// Return the total TLS serialized length (`len() + LEN_BYTES`).
        pub fn tlsSerializedLen(): usize {
            return _.vec.items.len + LEN_BYTES;
        }

        /// Serialize to `writer`.
        pub fn tlsSerialize(alloc: std.mem.Allocator, writer: *std.ArrayList(u8)): UsizeResult {
            return serializeFixedBytesTo(alloc, LEN_BYTES, _.vec.items, writer);
        }

        /// Serialize into a newly allocated byte list.
        pub fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult {
            return serializeFixedBytesOwned(alloc, LEN_BYTES, _.vec.items);
        }

        /// Deserialize from a `ByteReader`.
        pub static fn tlsDeserialize(alloc: std.mem.Allocator, reader: *ByteReader): TlsResult(Self) {
            const Res = TlsResult(Self);
            switch (deserializeFixedBytesReader(alloc, LEN_BYTES, reader)) {
                .ok => |buf| return Res { ok: Self { vec: buf } },
                .err => |e| return Res { err: e },
            }
        }

        /// Deserialize from a byte slice, returning value and remainder.
        pub static fn tlsDeserializeBytes(alloc: std.mem.Allocator, bytes: []const u8): TlsBytesResult(Self) {
            const Res = TlsBytesResult(Self);
            const Pair = DecodedPair(Self);
            switch (deserializeFixedBytesSlice(alloc, LEN_BYTES, bytes)) {
                .ok => |pair| return Res {
                    ok: Pair {
                        value: Self { vec: pair.value },
                        remainder: pair.remainder,
                    },
                },
                .err => |e| return Res { err: e },
            }
        }

        /// Deserialize from a byte slice, requiring all bytes to be consumed.
        pub static fn tlsDeserializeExact(alloc: std.mem.Allocator, bytes: []const u8): TlsResult(Self) {
            const Res = TlsResult(Self);
            switch (Self.tlsDeserializeBytes(alloc, bytes)) {
                .ok => |*pair| {
                    if (pair.remainder.len != 0) {
                        pair.value.deinit(alloc);
                        return Res { err: TlsError { TrailingData: {} } };
                    }
                    return Res { ok: pair.value };
                },
                .err => |e| return Res { err: e },
            }
        }
    };
}

/// Generic factory for `TlsByteSliceU8`, `TlsByteSliceU16`, `TlsByteSliceU24`, `TlsByteSliceU32`.
pub fn TlsByteSlice(comptime LEN_BYTES: usize): type {
    return struct {
        const Self = @This();
        pub bytes: []const u8,

        /// Wrap a byte slice.
        pub static fn new(slice: []const u8): Self {
            return Self { bytes: slice };
        }

        /// Get the raw byte slice.
        pub fn asSlice(): []const u8 {
            return _.bytes;
        }

        /// Get the number of bytes used for the length encoding prefix.
        pub static fn lenLen(): usize {
            return LEN_BYTES;
        }

        /// Return the total TLS serialized length (`bytes.len + LEN_BYTES`).
        pub fn tlsSerializedLen(): usize {
            return _.bytes.len + LEN_BYTES;
        }

        /// Serialize to `writer`.
        pub fn tlsSerialize(alloc: std.mem.Allocator, writer: *std.ArrayList(u8)): UsizeResult {
            return serializeFixedBytesTo(alloc, LEN_BYTES, _.bytes, writer);
        }

        /// Serialize into a newly allocated byte list.
        pub fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult {
            return serializeFixedBytesOwned(alloc, LEN_BYTES, _.bytes);
        }
    };
}

/// Byte vector with a 1-byte (`u8`) TLS length prefix.
pub const TlsByteVecU8 = TlsByteVec(1);
/// Byte vector with a 2-byte (`u16`) TLS length prefix.
pub const TlsByteVecU16 = TlsByteVec(2);
/// Byte vector with a 3-byte (`U24`) TLS length prefix.
pub const TlsByteVecU24 = TlsByteVec(3);
/// Byte vector with a 4-byte (`u32`) TLS length prefix.
pub const TlsByteVecU32 = TlsByteVec(4);

/// Borrowed byte slice with a 1-byte (`u8`) TLS length prefix.
pub const TlsByteSliceU8 = TlsByteSlice(1);
/// Borrowed byte slice with a 2-byte (`u16`) TLS length prefix.
pub const TlsByteSliceU16 = TlsByteSlice(2);
/// Borrowed byte slice with a 3-byte (`U24`) TLS length prefix.
pub const TlsByteSliceU24 = TlsByteSlice(3);
/// Borrowed byte slice with a 4-byte (`u32`) TLS length prefix.
pub const TlsByteSliceU32 = TlsByteSlice(4);
