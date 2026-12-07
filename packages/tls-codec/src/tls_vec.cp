// Generic length-prefixed TLS vectors, secret vectors, and slices:
// TlsVecU8, TlsVecU16, TlsVecU24, TlsVecU32,
// SecretTlsVecU8, SecretTlsVecU16, SecretTlsVecU24, SecretTlsVecU32,
// TlsSliceU8, TlsSliceU16, TlsSliceU24, TlsSliceU32,
// plus QUIC variable-length generic vector helpers.
// Ported 1:1 from Rust `tls_codec` 0.5.0 (`src/tls_vec.rs` and `src/quic_vec.rs`).
const std = @import("std");
import {
    TlsError,
    UsizeResult,
    BytesResult,
    ByteReader,
    DecodedPair,
    TlsResult,
    TlsBytesResult,
    lenAdd,
    checkedLenAdd,
    checkedAllocLen,
} from "./core_types.cp";
import { ContentLength, vlenReadLength, vlenWriteLength } from "./varint.cp";
import {
    MAX_LEN_U8,
    MAX_LEN_U16,
    MAX_LEN_U24,
    MAX_LEN_U32,
    writeFixedLenPrefix,
    readFixedLenPrefix,
    readFixedLenPrefixBytes,
} from "./tls_byte_vec.cp";

fn maxLenForPrefix(len_bytes: usize): usize {
    if (len_bytes == 1) {
        return MAX_LEN_U8;
    } else if (len_bytes == 2) {
        return MAX_LEN_U16;
    } else if (len_bytes == 3) {
        return MAX_LEN_U24;
    }
    return MAX_LEN_U32;
}

/// Generic TLS vector with a fixed-width (`LEN_BYTES` = 1, 2, 3, or 4) length prefix.
/// When `SECRET` is `true`, `zeroize()` and `deinit()` overwrite element memory with zeros.
pub fn TlsVecImpl(comptime T: type, comptime LEN_BYTES: usize, comptime SECRET: bool): type {
    return struct {
        const Self = @This();
        pub vec: std.ArrayList(T),

        /// Create a new TLS vector from an owned `std.ArrayList(T)`.
        pub static fn new(vec: std.ArrayList(T)): Self {
            return Self { vec: vec };
        }

        /// Create an empty TLS vector.
        pub static fn empty(): Self {
            return Self { vec: .empty };
        }

        /// Create a new TLS vector by copying elements from `slice`.
        pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const T): !Self {
            let buf: std.ArrayList(T) = .empty;
            errdefer buf.deinit(alloc);
            try buf.appendSlice(alloc, slice);
            return Self { vec: buf };
        }

        /// Zero out the backing element bytes in place (used by `SecretTlsVec*`).
        pub fn zeroize(*_) {
            let raw_bytes = std.mem.sliceAsBytes(_.vec.items);
            let i: usize = 0;
            while (i < raw_bytes.len) {
                raw_bytes[i] = 0;
                i += 1;
            }
        }

        /// Release memory held by this vector (zeroizing first if `SECRET` is `true`).
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            if (SECRET) {
                _.zeroize();
            }
            _.vec.deinit(alloc);
        }

        /// Get the number of elements in the vector.
        pub fn len(): usize {
            return _.vec.items.len;
        }

        /// Get a read-only slice of the elements.
        pub fn asSlice(): []const T {
            return _.vec.items;
        }

        /// Check if the vector is empty.
        pub fn isEmpty(): bool {
            return _.vec.items.len == 0;
        }

        /// Consume and return the underlying `std.ArrayList(T)`.
        pub fn intoVec(*_): std.ArrayList(T) {
            const res = _.vec;
            _.vec = .empty;
            return res;
        }

        /// Add an element to the end of the vector.
        pub fn push(*_, alloc: std.mem.Allocator, value: T): !void {
            try _.vec.append(alloc, value);
        }

        /// Remove and return the last element, or `null` if empty.
        pub fn pop(*_): T? {
            if (_.vec.items.len == 0) {
                return null;
            }
            const val = _.vec.items[_.vec.items.len - 1];
            _.vec.items.len -= 1;
            return val;
        }

        /// Remove and return the element at `idx`, preserving order.
        pub fn remove(*_, idx: usize): T {
            return _.vec.orderedRemove(idx);
        }

        /// Return the element at `idx`, or `null` if out of bounds.
        pub fn get(idx: usize): T? {
            if (idx >= _.vec.items.len) {
                return null;
            }
            return _.vec.items[idx];
        }

        /// Retain only the elements for which `predicate(elem)` returns `true`.
        pub fn retain(*_, predicate: fn (T): bool) {
            let write_idx: usize = 0;
            let read_idx: usize = 0;
            while (read_idx < _.vec.items.len) {
                if (predicate(_.vec.items[read_idx])) {
                    _.vec.items[write_idx] = _.vec.items[read_idx];
                    write_idx += 1;
                }
                read_idx += 1;
            }
            _.vec.items.len = write_idx;
        }

        /// Get the number of bytes used for the length encoding prefix.
        pub static fn lenLen(): usize {
            return LEN_BYTES;
        }

        /// Compute the total TLS serialized length in bytes using `elem_len`.
        pub fn tlsSerializedLen(elem_len: fn (T): usize): usize {
            let total: usize = LEN_BYTES;
            for (elem of _.vec.items) {
                total = lenAdd(total, elem_len(elem));
            }
            return total;
        }

        /// Serialize all elements with the fixed-width byte-length prefix to `writer`.
        pub fn tlsSerialize(
            alloc: std.mem.Allocator,
            writer: *std.ArrayList(u8),
            elem_len: fn (T): usize,
            elem_ser: fn (std.mem.Allocator, T, *std.ArrayList(u8)): UsizeResult,
        ): UsizeResult {
            let byte_length: usize = 0;
            for (elem of _.vec.items) {
                switch (checkedLenAdd(byte_length, elem_len(elem))) {
                    .ok => |n| byte_length = n,
                    .err => |e| return UsizeResult { err: e },
                }
            }
            let expected_total: usize = 0;
            switch (checkedLenAdd(byte_length, LEN_BYTES)) {
                .ok => |n| expected_total = n,
                .err => |e| return UsizeResult { err: e },
            }
            if (byte_length > maxLenForPrefix(LEN_BYTES)) {
                return UsizeResult { err: TlsError { InvalidVectorLength: {} } };
            }

            let written: usize = 0;
            switch (writeFixedLenPrefix(alloc, LEN_BYTES, byte_length, writer)) {
                .ok => |n| written = n,
                .err => |e| return UsizeResult { err: e },
            }
            for (elem of _.vec.items) {
                switch (elem_ser(alloc, elem, writer)) {
                    .ok => |n| written += n,
                    .err => |e| return UsizeResult { err: e },
                }
            }
            if (written != expected_total) {
                return UsizeResult { err: TlsError { EncodingError: "serialized byte count mismatch" } };
            }
            return UsizeResult { ok: written };
        }

        /// Deserialize from a `ByteReader` using `elem_deser`, enforcing exact declared byte length
        /// and rejecting zero-length elements to prevent infinite loops.
        pub static fn tlsDeserialize(
            alloc: std.mem.Allocator,
            reader: *ByteReader,
            elem_deser: fn (*ByteReader): TlsResult(T),
        ): TlsResult(Self) {
            const Res = TlsResult(Self);
            let length: usize = 0;
            switch (readFixedLenPrefix(LEN_BYTES, reader)) {
                .ok => |n| length = n,
                .err => |e| return Res { err: e },
            }
            if (reader.remaining() < length) {
                return Res { err: TlsError { EndOfStream: {} } };
            }
            let sub = reader.takeSubReader(length);
            let result: std.ArrayList(T) = .empty;
            while (sub.remaining() > 0) {
                const before = sub.remaining();
                switch (elem_deser(&sub)) {
                    .ok => |elem| {
                        if (sub.remaining() == before) {
                            result.deinit(alloc);
                            return Res {
                                err: TlsError { DecodingError: "Vector element consumed 0 bytes; refusing to loop" },
                            };
                        }
                        result.append(alloc, elem) catch {
                            result.deinit(alloc);
                            return Res { err: TlsError { DecodingError: "out of memory" } };
                        };
                    },
                    .err => |e| {
                        result.deinit(alloc);
                        return Res { err: e };
                    },
                }
            }
            return Res { ok: Self { vec: result } };
        }

        /// Deserialize from a byte slice, returning the vector and unread remainder.
        pub static fn tlsDeserializeBytes(
            alloc: std.mem.Allocator,
            bytes: []const u8,
            elem_deser: fn ([]const u8): TlsBytesResult(T),
        ): TlsBytesResult(Self) {
            const Res = TlsBytesResult(Self);
            const Pair = DecodedPair(Self);
            let length: usize = 0;
            let remainder: []const u8 = bytes;
            switch (readFixedLenPrefixBytes(LEN_BYTES, bytes)) {
                .ok => |p| {
                    length = p.value;
                    remainder = p.remainder;
                },
                .err => |e| return Res { err: e },
            }

            let result: std.ArrayList(T) = .empty;
            let read_bytes: usize = 0;
            while (read_bytes < length) {
                switch (elem_deser(remainder)) {
                    .ok => |pair| {
                        const consumed = remainder.len - pair.remainder.len;
                        remainder = pair.remainder;
                        if (consumed == 0) {
                            result.deinit(alloc);
                            return Res {
                                err: TlsError { DecodingError: "Vector element consumed 0 bytes; refusing to loop" },
                            };
                        }
                        result.append(alloc, pair.value) catch {
                            result.deinit(alloc);
                            return Res { err: TlsError { DecodingError: "out of memory" } };
                        };
                        read_bytes += consumed;
                    },
                    .err => |e| {
                        result.deinit(alloc);
                        return Res { err: e };
                    },
                }
            }
            if (read_bytes != length) {
                result.deinit(alloc);
                return Res {
                    err: TlsError { DecodingError: "Vector length mismatch" },
                };
            }
            return Res {
                ok: Pair {
                    value: Self { vec: result },
                    remainder: remainder,
                },
            };
        }
    };
}

/// Generic borrowed TLS slice with a fixed-width (`LEN_BYTES` = 1, 2, 3, or 4) length prefix.
pub fn TlsSliceImpl(comptime T: type, comptime LEN_BYTES: usize): type {
    return struct {
        const Self = @This();
        pub items: []const T,

        /// Wrap a slice of `T`.
        pub static fn new(slice: []const T): Self {
            return Self { items: slice };
        }

        /// Get the raw slice.
        pub fn asSlice(): []const T {
            return _.items;
        }

        /// Get the number of bytes used for the length encoding prefix.
        pub static fn lenLen(): usize {
            return LEN_BYTES;
        }

        /// Compute the total TLS serialized length in bytes.
        pub fn tlsSerializedLen(elem_len: fn (T): usize): usize {
            let total: usize = LEN_BYTES;
            for (elem of _.items) {
                total = lenAdd(total, elem_len(elem));
            }
            return total;
        }

        /// Serialize all elements with the fixed-width length prefix to `writer`.
        pub fn tlsSerialize(
            alloc: std.mem.Allocator,
            writer: *std.ArrayList(u8),
            elem_len: fn (T): usize,
            elem_ser: fn (std.mem.Allocator, T, *std.ArrayList(u8)): UsizeResult,
        ): UsizeResult {
            let byte_length: usize = 0;
            for (elem of _.items) {
                switch (checkedLenAdd(byte_length, elem_len(elem))) {
                    .ok => |n| byte_length = n,
                    .err => |e| return UsizeResult { err: e },
                }
            }
            let expected_total: usize = 0;
            switch (checkedLenAdd(byte_length, LEN_BYTES)) {
                .ok => |n| expected_total = n,
                .err => |e| return UsizeResult { err: e },
            }
            if (byte_length > maxLenForPrefix(LEN_BYTES)) {
                return UsizeResult { err: TlsError { InvalidVectorLength: {} } };
            }

            let written: usize = 0;
            switch (writeFixedLenPrefix(alloc, LEN_BYTES, byte_length, writer)) {
                .ok => |n| written = n,
                .err => |e| return UsizeResult { err: e },
            }
            for (elem of _.items) {
                switch (elem_ser(alloc, elem, writer)) {
                    .ok => |n| written += n,
                    .err => |e| return UsizeResult { err: e },
                }
            }
            if (written != expected_total) {
                return UsizeResult { err: TlsError { EncodingError: "serialized byte count mismatch" } };
            }
            return UsizeResult { ok: written };
        }
    };
}

/// Generic TLS vector with a 1-byte (`u8`) length prefix.
pub fn TlsVecU8(comptime T: type): type {
    return TlsVecImpl(T, 1, false);
}

/// Generic TLS vector with a 2-byte (`u16`) length prefix.
pub fn TlsVecU16(comptime T: type): type {
    return TlsVecImpl(T, 2, false);
}

/// Generic TLS vector with a 3-byte (`U24`) length prefix.
pub fn TlsVecU24(comptime T: type): type {
    return TlsVecImpl(T, 3, false);
}

/// Generic TLS vector with a 4-byte (`u32`) length prefix.
pub fn TlsVecU32(comptime T: type): type {
    return TlsVecImpl(T, 4, false);
}

/// Zeroizing secret TLS vector with a 1-byte (`u8`) length prefix.
pub fn SecretTlsVecU8(comptime T: type): type {
    return TlsVecImpl(T, 1, true);
}

/// Zeroizing secret TLS vector with a 2-byte (`u16`) length prefix.
pub fn SecretTlsVecU16(comptime T: type): type {
    return TlsVecImpl(T, 2, true);
}

/// Zeroizing secret TLS vector with a 3-byte (`U24`) length prefix.
pub fn SecretTlsVecU24(comptime T: type): type {
    return TlsVecImpl(T, 3, true);
}

/// Zeroizing secret TLS vector with a 4-byte (`u32`) length prefix.
pub fn SecretTlsVecU32(comptime T: type): type {
    return TlsVecImpl(T, 4, true);
}

/// Generic borrowed TLS slice with a 1-byte (`u8`) length prefix.
pub fn TlsSliceU8(comptime T: type): type {
    return TlsSliceImpl(T, 1);
}

/// Generic borrowed TLS slice with a 2-byte (`u16`) length prefix.
pub fn TlsSliceU16(comptime T: type): type {
    return TlsSliceImpl(T, 2);
}

/// Generic borrowed TLS slice with a 3-byte (`U24`) length prefix.
pub fn TlsSliceU24(comptime T: type): type {
    return TlsSliceImpl(T, 3);
}

/// Generic borrowed TLS slice with a 4-byte (`u32`) length prefix.
pub fn TlsSliceU32(comptime T: type): type {
    return TlsSliceImpl(T, 4);
}

// ============================================================================
// QUIC variable-length generic slice/vector codec helpers (`quic_vec.rs`)
// ============================================================================

/// Compute the QUIC varint-prefixed serialized length of a slice of `T`.
pub fn vlenSliceSerializedLen(comptime T: type, items: []const T, elem_len: fn (T): usize): usize {
    let content_length: usize = 0;
    for (elem of items) {
        content_length = lenAdd(content_length, elem_len(elem));
    }
    switch (ContentLength.fromUsize(content_length)) {
        .ok => |cl| return lenAdd(content_length, cl.tlsSerializedLen()),
        .err => |_| return content_length,
    }
}

/// Serialize a slice of `T` with a QUIC varint length prefix to `writer`.
pub fn vlenSerializeSlice(
    comptime T: type,
    alloc: std.mem.Allocator,
    items: []const T,
    writer: *std.ArrayList(u8),
    elem_len: fn (T): usize,
    elem_ser: fn (std.mem.Allocator, T, *std.ArrayList(u8)): UsizeResult,
): UsizeResult {
    let content_length: usize = 0;
    for (elem of items) {
        switch (checkedLenAdd(content_length, elem_len(elem))) {
            .ok => |n| content_length = n,
            .err => |e| return UsizeResult { err: e },
        }
    }
    let len_len: usize = 0;
    switch (vlenWriteLength(alloc, writer, content_length)) {
        .ok => |n| len_len = n,
        .err => |e| return UsizeResult { err: e },
    }
    for (elem of items) {
        switch (elem_ser(alloc, elem, writer)) {
            .ok => |_| {},
            .err => |e| return UsizeResult { err: e },
        }
    }
    return checkedLenAdd(content_length, len_len);
}

/// Deserialize a QUIC varint-prefixed vector of `T` from a `ByteReader`.
pub fn vlenDeserializeVec(
    comptime T: type,
    alloc: std.mem.Allocator,
    reader: *ByteReader,
    elem_deser: fn (*ByteReader): TlsResult(T),
): TlsResult(std.ArrayList(T)) {
    const Res = TlsResult(std.ArrayList(T));
    let length: usize = 0;
    switch (vlenReadLength(reader)) {
        .ok => |vr| length = vr.length,
        .err => |e| return Res { err: e },
    }
    if (length == 0) {
        return Res { ok: .empty };
    }
    if (reader.remaining() < length) {
        return Res { err: TlsError { EndOfStream: {} } };
    }
    let sub = reader.takeSubReader(length);
    let result: std.ArrayList(T) = .empty;
    while (sub.remaining() > 0) {
        const before = sub.remaining();
        switch (elem_deser(&sub)) {
            .ok => |elem| {
                if (sub.remaining() == before) {
                    result.deinit(alloc);
                    return Res {
                        err: TlsError { DecodingError: "Vector element consumed 0 bytes; refusing to loop" },
                    };
                }
                result.append(alloc, elem) catch {
                    result.deinit(alloc);
                    return Res { err: TlsError { DecodingError: "out of memory" } };
                };
            },
            .err => |e| {
                result.deinit(alloc);
                return Res { err: e };
            },
        }
    }
    return Res { ok: result };
}
