// Variable-length encoded unsigned integer (RFC 9000) and QUIC/MLS content length helpers.
// Ported 1:1 from Rust `tls_codec` 0.5.0 (`src/varint.rs` and `src/quic_vec.rs::rw`).
const std = @import("std");
import {
    TlsError,
    UsizeResult,
    BytesResult,
    ByteReader,
    DecodedPair,
    TlsResult,
    TlsBytesResult,
} from "./core_types.cp";

/// Maximum MLS variable-length vector length (`2^30 - 1`).
pub const MAX_MLS_LEN: u64 = 0x3FFF_FFFF;

/// Decoded first-byte prefix `(initial_value, encoded_byte_len)` of a `TlsVarInt`.
pub struct VarIntPrefix {
    pub value: usize,
    pub len: usize,
}

/// Decoded variable-length vector length and number of length-prefix bytes consumed.
pub struct VlenReadResult {
    pub length: usize,
    pub len_len: usize,
}

/// Calculates the initial value and total encoded byte length from the first byte of a `TlsVarInt`.
pub fn calculateValue(byte: u8): TlsResult(VarIntPrefix) {
    const Res = TlsResult(VarIntPrefix);
    const val: usize = @as(usize, byte & 0x3F);
    const len_log: usize = @as(usize, byte >> 6);
    if (len_log > TlsVarInt.MAX_LOG) {
        return Res { err: TlsError { InvalidVectorLength: {} } };
    }
    let byte_len: usize = 1;
    if (len_log == 0) {
        byte_len = 1;
    } else if (len_log == 1) {
        byte_len = 2;
    } else if (len_log == 2) {
        byte_len = 4;
    } else {
        byte_len = 8;
    }
    return Res {
        ok: VarIntPrefix {
            value: val,
            len: byte_len,
        },
    };
}

/// Validate minimal varint encoding length (used in MLS mode).
pub fn checkMinLen(val: u64, encoded_len: usize, enforce_minimal: bool): TlsError? {
    if (!enforce_minimal) {
        return null;
    }
    switch (TlsVarInt.tryNew(val)) {
        .ok => |v| {
            if (v.bytesLen() != encoded_len) {
                return TlsError { InvalidVectorLength: {} };
            }
            return null;
        },
        .err => |e| return e,
    }
}

/// Variable-length encoded unsigned integer as defined in RFC 9000.
pub struct TlsVarInt {
    pub raw: u64,

    /// The largest value that can be represented by `TlsVarInt` (`2^62 - 1`).
    pub const MAX: u64 = 0x3FFF_FFFF_FFFF_FFFF;
    /// Maximum 2-bit log2 length prefix value.
    pub const MAX_LOG: usize = 3;

    /// Wraps an unsigned integer as a variable-length int.
    /// Returns `TlsError.InvalidVectorLength` if `val > TlsVarInt.MAX`.
    pub static fn tryNew(val: u64): TlsResult(TlsVarInt) {
        const Res = TlsResult(TlsVarInt);
        if (val > TlsVarInt.MAX) {
            return Res { err: TlsError { InvalidVectorLength: {} } };
        }
        return Res { ok: TlsVarInt { raw: val } };
    }

    /// Alias for `tryNew` (mirrors `TryFrom<u64>`).
    pub static fn tryFromU64(val: u64): TlsResult(TlsVarInt) {
        return TlsVarInt.tryNew(val);
    }

    /// Returns the `u64` value of this variable-length int.
    pub fn value(): u64 {
        return _.raw;
    }

    /// Return `true` if equal to `other`.
    pub fn eql(other: TlsVarInt): bool {
        return _.raw == other.raw;
    }

    /// Returns the number of bytes required to encode this variable-length int (1, 2, 4, or 8).
    pub fn bytesLen(): usize {
        if (_.raw <= 0x3F) {
            return 1;
        } else if (_.raw <= 0x3FFF) {
            return 2;
        } else if (_.raw <= 0x3FFFFFFF) {
            return 4;
        } else {
            return 8;
        }
    }

    /// Serialized length in bytes (mirrors `Size::tls_serialized_len`).
    pub fn tlsSerializedLen(): usize {
        return _.bytesLen();
    }

    /// Writes the encoded bytes of this variable-length int at the beginning of `buf`.
    /// Returns the number of bytes written.
    pub fn writeBytes(buf: []u8): UsizeResult {
        const len = _.bytesLen();
        if (buf.len < len) {
            return UsizeResult { err: TlsError { InvalidVectorLength: {} } };
        }
        let i: usize = 0;
        while (i < len) {
            buf[i] = 0;
            i += 1;
        }
        if (len == 1) {
            buf[0] = 0x00;
        } else if (len == 2) {
            buf[0] = 0x40;
        } else if (len == 4) {
            buf[0] = 0x80;
        } else if (len == 8) {
            buf[0] = 0xC0;
        } else {
            return UsizeResult { err: TlsError { LibraryError: {} } };
        }

        let val = _.raw;
        let idx: usize = len;
        while (idx > 0) {
            idx -= 1;
            buf[idx] |= @as(u8, @intCast(val & 0xFF));
            val >>= 8;
        }
        return UsizeResult { ok: len };
    }

    /// Serialize this `TlsVarInt` to `writer`, returning bytes written.
    pub fn tlsSerialize(alloc: std.mem.Allocator, writer: *std.ArrayList(u8)): UsizeResult {
        let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        let len: usize = 0;
        switch (_.writeBytes(&buf)) {
            .ok => |n| len = n,
            .err => |e| return UsizeResult { err: e },
        }
        writer.appendSlice(alloc, buf[0..len]) catch {
            return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
        };
        return UsizeResult { ok: len };
    }

    /// Serialize this `TlsVarInt` into a newly allocated byte list.
    pub fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult {
        let out: std.ArrayList(u8) = .empty;
        switch (_.tlsSerialize(alloc, &out)) {
            .ok => |_| return BytesResult { ok: out },
            .err => |e| {
                out.deinit(alloc);
                return BytesResult { err: e };
            },
        }
    }

    /// Deserialize a `TlsVarInt` from a `ByteReader`.
    pub static fn tlsDeserialize(reader: *ByteReader): TlsResult(TlsVarInt) {
        return TlsVarInt.tlsDeserializeWithMode(reader, false);
    }

    /// Deserialize a `TlsVarInt` from a `ByteReader`, optionally enforcing minimal MLS encoding.
    pub static fn tlsDeserializeWithMode(reader: *ByteReader, enforce_minimal: bool): TlsResult(TlsVarInt) {
        const Res = TlsResult(TlsVarInt);
        let len_byte: u8 = 0;
        switch (reader.readByte()) {
            .ok => |b| len_byte = b,
            .err => |e| return Res { err: e },
        }

        let prefix = VarIntPrefix { value: 0, len: 1 };
        switch (calculateValue(len_byte)) {
            .ok => |p| prefix = p,
            .err => |e| return Res { err: e },
        }

        let val: u64 = @as(u64, @intCast(prefix.value));
        let i: usize = 1;
        while (i < prefix.len) {
            switch (reader.readByte()) {
                .ok => |next_b| val = (val << 8) + @as(u64, next_b),
                .err => |e| return Res { err: e },
            }
            i += 1;
        }

        const min_err = checkMinLen(val, prefix.len, enforce_minimal);
        if (min_err != null) {
            return Res { err: min_err.? };
        }
        return Res { ok: TlsVarInt { raw: val } };
    }

    /// Deserialize a `TlsVarInt` from a byte slice, returning value and remaining slice.
    pub static fn tlsDeserializeBytes(bytes: []const u8): TlsBytesResult(TlsVarInt) {
        return TlsVarInt.tlsDeserializeBytesWithMode(bytes, false);
    }

    /// Deserialize a `TlsVarInt` from a byte slice, optionally enforcing minimal MLS encoding.
    pub static fn tlsDeserializeBytesWithMode(bytes: []const u8, enforce_minimal: bool): TlsBytesResult(TlsVarInt) {
        const Res = TlsBytesResult(TlsVarInt);
        const Pair = DecodedPair(TlsVarInt);
        let reader = ByteReader.new(bytes);
        switch (TlsVarInt.tlsDeserializeWithMode(&reader, enforce_minimal)) {
            .ok => |v| return Res {
                ok: Pair {
                    value: v,
                    remainder: reader.rest(),
                },
            },
            .err => |e| return Res { err: e },
        }
    }

    /// Deserialize a `TlsVarInt` from a byte slice, requiring all bytes to be consumed.
    pub static fn tlsDeserializeExact(bytes: []const u8): TlsResult(TlsVarInt) {
        const Res = TlsResult(TlsVarInt);
        switch (TlsVarInt.tlsDeserializeBytes(bytes)) {
            .ok => |pair| {
                if (pair.remainder.len != 0) {
                    return Res { err: TlsError { TrailingData: {} } };
                }
                return Res { ok: pair.value };
            },
            .err => |e| return Res { err: e },
        }
    }
}

/// Thin wrapper around `TlsVarInt` representing the length of encoded variable-length vector content.
pub struct ContentLength {
    pub inner: TlsVarInt,

    /// Create a `ContentLength` from a `TlsVarInt`.
    pub static fn new(val: TlsVarInt): TlsResult(ContentLength) {
        const Res = TlsResult(ContentLength);
        return Res { ok: ContentLength { inner: val } };
    }

    /// Create a `ContentLength` enforcing the 30-bit MLS maximum.
    pub static fn newMls(val: TlsVarInt): TlsResult(ContentLength) {
        const Res = TlsResult(ContentLength);
        if (val.value() > MAX_MLS_LEN) {
            return Res { err: TlsError { InvalidVectorLength: {} } };
        }
        return Res { ok: ContentLength { inner: val } };
    }

    /// Create a `ContentLength` from a `usize`.
    pub static fn fromUsize(val: usize): TlsResult(ContentLength) {
        const Res = TlsResult(ContentLength);
        switch (TlsVarInt.tryNew(@as(u64, @intCast(val)))) {
            .ok => |vi| return ContentLength.new(vi),
            .err => |e| return Res { err: e },
        }
    }

    /// Return the serialized length in bytes of this length prefix.
    pub fn tlsSerializedLen(): usize {
        return _.inner.tlsSerializedLen();
    }
}

/// Read the length of a variable-length vector from `reader` (mirrors `vlen::read_length`).
/// Returns `{ length, len_len }`.
pub fn vlenReadLength(reader: *ByteReader): TlsResult(VlenReadResult) {
    const Res = TlsResult(VlenReadResult);
    switch (TlsVarInt.tlsDeserialize(reader)) {
        .ok => |vi| {
            const val_u64 = vi.value();
            if (val_u64 > @as(u64, @intCast(std.math.maxInt(usize)))) {
                return Res { err: TlsError { InvalidVectorLength: {} } };
            }
            return Res {
                ok: VlenReadResult {
                    length: @as(usize, @intCast(val_u64)),
                    len_len: vi.bytesLen(),
                },
            };
        },
        .err => |e| return Res { err: e },
    }
}

/// Write the variable-length prefix for `content_length` to `writer` (mirrors `vlen::write_length`).
pub fn vlenWriteLength(alloc: std.mem.Allocator, writer: *std.ArrayList(u8), content_length: usize): UsizeResult {
    switch (ContentLength.fromUsize(content_length)) {
        .ok => |cl| return cl.inner.tlsSerialize(alloc, writer),
        .err => |e| return UsizeResult { err: e },
    }
}
