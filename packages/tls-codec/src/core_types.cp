// Core error types, length helpers, bounded reader, and RFC 5246 U24 type.
// Ported 1:1 from Rust `tls_codec` 0.5.0 (`src/lib.rs`).
const std = @import("std");

/// Upper bound on an up-front allocation sized from an untrusted length hint, so
/// that a bogus (large) length field can't trigger a huge allocation before any
/// data is read.
pub const MAX_PREALLOC: usize = 4096;

/// Maximum safe allocation capacity (`isize::MAX` on 64-bit platforms).
pub const MAX_ALLOC_CAPACITY: usize = @as(usize, @intCast(std.math.maxInt(i64)));

/// Errors that are thrown by this crate.
pub union(enum) TlsError {
    /// An error occurred during encoding.
    EncodingError: []const u8,
    /// The length of a vector is invalid.
    InvalidVectorLength: void,
    /// Error writing everything out (kept for compatibility).
    InvalidWriteLength: []const u8,
    /// Invalid input when trying to decode a primitive integer.
    InvalidInput: void,
    /// An error occurred during decoding.
    DecodingError: []const u8,
    /// Reached the end of a byte stream.
    EndOfStream: void,
    /// Found unexpected data after deserializing.
    TrailingData: void,
    /// An unknown value in an enum.
    UnknownValue: u64,
    /// An internal library error that indicates a bug.
    LibraryError: void,

    /// Return `true` if two `TlsError` values have the same variant and payload.
    pub fn eql(other: TlsError): bool {
        switch (_) {
            .EncodingError => |a| switch (other) {
                .EncodingError => |b| return std.mem.eql(u8, a, b),
                else => return false,
            },
            .InvalidVectorLength => switch (other) {
                .InvalidVectorLength => return true,
                else => return false,
            },
            .InvalidWriteLength => |a| switch (other) {
                .InvalidWriteLength => |b| return std.mem.eql(u8, a, b),
                else => return false,
            },
            .InvalidInput => switch (other) {
                .InvalidInput => return true,
                else => return false,
            },
            .DecodingError => |a| switch (other) {
                .DecodingError => |b| return std.mem.eql(u8, a, b),
                else => return false,
            },
            .EndOfStream => switch (other) {
                .EndOfStream => return true,
                else => return false,
            },
            .TrailingData => switch (other) {
                .TrailingData => return true,
                else => return false,
            },
            .UnknownValue => |a| switch (other) {
                .UnknownValue => |b| return a == b,
                else => return false,
            },
            .LibraryError => switch (other) {
                .LibraryError => return true,
                else => return false,
            },
        }
    }
}

/// Format a `TlsError` into a human-readable string slice.
pub fn formatTlsError(err: TlsError): []const u8 {
    switch (err) {
        .EncodingError => |msg| return msg,
        .InvalidVectorLength => return "InvalidVectorLength",
        .InvalidWriteLength => |msg| return msg,
        .InvalidInput => return "InvalidInput",
        .DecodingError => |msg| return msg,
        .EndOfStream => return "EndOfStream",
        .TrailingData => return "TrailingData",
        .UnknownValue => |_| return "UnknownValue",
        .LibraryError => return "LibraryError",
    }
}

/// Result holding a `usize` or a `TlsError`.
pub union(enum) UsizeResult {
    ok: usize,
    err: TlsError,
}

/// Result holding a `u8` or a `TlsError`.
pub union(enum) U8Result {
    ok: u8,
    err: TlsError,
}

/// Result holding a `u16` or a `TlsError`.
pub union(enum) U16Result {
    ok: u16,
    err: TlsError,
}

/// Result holding a `u32` or a `TlsError`.
pub union(enum) U32Result {
    ok: u32,
    err: TlsError,
}

/// Result holding a `u64` or a `TlsError`.
pub union(enum) U64Result {
    ok: u64,
    err: TlsError,
}

/// Result holding a `U24` or a `TlsError`.
pub union(enum) U24Result {
    ok: U24,
    err: TlsError,
}

/// Result holding an owned byte buffer `std.ArrayList(u8)` or a `TlsError`.
pub union(enum) BytesResult {
    ok: std.ArrayList(u8),
    err: TlsError,
}

/// Generic result holding a decoded value and the remaining unread byte slice.
pub fn DecodedPair(comptime T: type): type {
    return struct {
        pub value: T,
        pub remainder: []const u8,
    };
}

/// Generic result union for `tlsDeserialize` / `tlsDeserializeExact`.
pub fn TlsResult(comptime T: type): type {
    return union(enum) {
        ok: T,
        err: TlsError,
    };
}

/// Generic result union for `tlsDeserializeBytes`.
pub fn TlsBytesResult(comptime T: type): type {
    return union(enum) {
        ok: DecodedPair(T),
        err: TlsError,
    };
}

/// Adds two serialized-length components with saturation on overflow.
pub fn lenAdd(a: usize, b: usize): usize {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) {
        return std.math.maxInt(usize);
    }
    return res[0];
}

/// Adds two serialized-length components, returning `TlsError.InvalidVectorLength` on overflow.
pub fn checkedLenAdd(a: usize, b: usize): UsizeResult {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) {
        return UsizeResult { err: TlsError { InvalidVectorLength: {} } };
    }
    return UsizeResult { ok: res[0] };
}

/// Validates `len` as a vector capacity (must not exceed `MAX_ALLOC_CAPACITY`).
pub fn checkedCapacity(len: usize): UsizeResult {
    if (len > MAX_ALLOC_CAPACITY) {
        return UsizeResult { err: TlsError { InvalidVectorLength: {} } };
    }
    return UsizeResult { ok: len };
}

/// Adds two length components and validates the result as a vector capacity.
pub fn checkedAllocLen(a: usize, b: usize): UsizeResult {
    return checkedCapacity(lenAdd(a, b));
}

/// In-memory byte stream reader with optional bounded `limit` (mirrors `std::io::Read` + `Take`).
pub struct ByteReader {
    pub data: []const u8,
    pub pos: usize,

    /// Create a new `ByteReader` over `data`.
    pub static fn new(data: []const u8): ByteReader {
        return ByteReader {
            data: data,
            pos: 0,
        };
    }

    /// Return the number of unread bytes remaining.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }

    /// Return the unread tail slice.
    pub fn rest(): []const u8 {
        if (_.pos >= _.data.len) {
            return _.data[_.data.len..];
        }
        return _.data[_.pos..];
    }

    /// Return `true` if all bytes have been consumed.
    pub fn isEmpty(): bool {
        return _.remaining() == 0;
    }

    /// Read a single byte, returning `TlsError.EndOfStream` if exhausted.
    pub fn readByte(*_): U8Result {
        if (_.pos >= _.data.len) {
            return U8Result { err: TlsError { EndOfStream: {} } };
        }
        const b = _.data[_.pos];
        _.pos += 1;
        return U8Result { ok: b };
    }

    /// Read exact `dst.len` bytes into `dst`, or return `TlsError.EndOfStream`.
    pub fn readExact(*_, dst: []u8): TlsError? {
        if (_.remaining() < dst.len) {
            return TlsError { EndOfStream: {} };
        }
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += dst.len;
        return null;
    }

    /// Create a sub-reader bounded to at most `max_len` bytes, advancing this reader by the same amount
    /// if `max_len` bytes are available (or remaining bytes otherwise).
    pub fn takeSubReader(*_, max_len: usize): ByteReader {
        const avail = _.remaining();
        const count = if (max_len < avail) max_len else avail;
        const sub_slice = _.data[_.pos..(_.pos + count)];
        _.pos += count;
        return ByteReader.new(sub_slice);
    }
}

/// Read exactly `len` bytes from `reader` into a freshly allocated byte list,
/// capping the initial pre-allocation to `MAX_PREALLOC`.
pub fn readBytesBounded(alloc: std.mem.Allocator, reader: *ByteReader, len: usize): BytesResult {
    if (len > MAX_ALLOC_CAPACITY) {
        return BytesResult { err: TlsError { InvalidVectorLength: {} } };
    }
    if (reader.remaining() < len) {
        return BytesResult { err: TlsError { EndOfStream: {} } };
    }

    const init_cap = if (len < MAX_PREALLOC) len else MAX_PREALLOC;
    let result: std.ArrayList(u8) = .empty;
    result.ensureTotalCapacity(alloc, init_cap) catch {
        return BytesResult { err: TlsError { DecodingError: "out of memory" } };
    };

    const chunk = reader.data[reader.pos..(reader.pos + len)];
    result.appendSlice(alloc, chunk) catch {
        result.deinit(alloc);
        return BytesResult { err: TlsError { DecodingError: "out of memory" } };
    };
    reader.pos += len;
    return BytesResult { ok: result };
}

/// Securely zero out a mutable byte slice (mirrors `zeroize::Zeroize`).
pub fn zeroizeBytes(slice: []u8) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = 0;
        i += 1;
    }
}

/// Format a byte slice as lowercase hex (`0x...`) or `b""` when empty, matching `tls_codec` Debug output.
pub fn appendHexDebug(alloc: std.mem.Allocator, out: *std.ArrayList(u8), data: []const u8): !void {
    const hex_chars = "0123456789abcdef";
    if (data.len == 0) {
        try out.appendSlice(alloc, "b\"\"");
        return;
    }
    try out.appendSlice(alloc, "0x");
    for (b of data) {
        const hi: usize = @as(usize, @intCast((b >> 4) & 0x0F));
        const lo: usize = @as(usize, @intCast(b & 0x0F));
        try out.append(alloc, hex_chars[hi]);
        try out.append(alloc, hex_chars[lo]);
    }
}

/// A 3-byte wide unsigned integer type as defined in RFC 5246 Section 4.4.
pub struct U24 {
    pub bytes: [3]u8,

    /// Maximum value representable by `U24` (`0xFFFFFF` = 16,777,215).
    pub const MAX: U24 = U24 { bytes: [255, 255, 255] };
    /// Minimum value representable by `U24` (`0`).
    pub const MIN: U24 = U24 { bytes: [0, 0, 0] };
    /// Maximum value as `usize`.
    pub const MAX_USIZE: usize = 0xFFFFFF;

    /// Construct a `U24` from 3 big-endian bytes.
    pub static fn fromBeBytes(b: [3]u8): U24 {
        return U24 { bytes: b };
    }

    /// Return the 3 big-endian bytes of this `U24`.
    pub fn toBeBytes(): [3]u8 {
        return _.bytes;
    }

    /// Convert this `U24` into a `usize`.
    pub fn toUsize(): usize {
        return (@as(usize, _.bytes[0]) << 16)
            | (@as(usize, _.bytes[1]) << 8)
            | @as(usize, _.bytes[2]);
    }

    /// Try to convert a `usize` into a `U24`, returning `TlsError.LibraryError` if > 2^24 - 1.
    pub static fn tryFromUsize(value: usize): U24Result {
        if (value > 0xFFFFFF) {
            return U24Result { err: TlsError { LibraryError: {} } };
        }
        return U24Result {
            ok: U24 {
                bytes: [
                    @as(u8, @intCast((value >> 16) & 0xFF)),
                    @as(u8, @intCast((value >> 8) & 0xFF)),
                    @as(u8, @intCast(value & 0xFF)),
                ],
            },
        };
    }

    /// Return `true` if `other` has the same byte representation.
    pub fn eql(other: U24): bool {
        return _.bytes[0] == other.bytes[0]
            and _.bytes[1] == other.bytes[1]
            and _.bytes[2] == other.bytes[2];
    }

    /// Serialized length in bytes (always 3).
    pub fn tlsSerializedLen(): usize {
        return 3;
    }

    /// Serialize this `U24` to `writer`, returning bytes written (3).
    pub fn tlsSerialize(alloc: std.mem.Allocator, writer: *std.ArrayList(u8)): UsizeResult {
        writer.appendSlice(alloc, &_.bytes) catch {
            return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
        };
        return UsizeResult { ok: 3 };
    }

    /// Serialize this `U24` into a newly allocated byte list.
    pub fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult {
        let out: std.ArrayList(u8) = .empty;
        out.appendSlice(alloc, &_.bytes) catch {
            out.deinit(alloc);
            return BytesResult { err: TlsError { EncodingError: "out of memory" } };
        };
        return BytesResult { ok: out };
    }

    /// Deserialize a `U24` from `reader`.
    pub static fn tlsDeserialize(reader: *ByteReader): U24Result {
        let buf: [3]u8 = [0, 0, 0];
        const e = reader.readExact(&buf);
        if (e != null) {
            return U24Result { err: e.? };
        }
        return U24Result { ok: U24 { bytes: buf } };
    }

    /// Deserialize a `U24` from a byte slice, returning the value and remaining slice.
    pub static fn tlsDeserializeBytes(bytes: []const u8): TlsBytesResult(U24) {
        const Res = TlsBytesResult(U24);
        const Pair = DecodedPair(U24);
        if (bytes.len < 3) {
            return Res { err: TlsError { EndOfStream: {} } };
        }
        return Res {
            ok: Pair {
                value: U24 { bytes: [bytes[0], bytes[1], bytes[2]] },
                remainder: bytes[3..],
            },
        };
    }

    /// Deserialize a `U24` from a byte slice, requiring all bytes to be consumed.
    pub static fn tlsDeserializeExact(bytes: []const u8): U24Result {
        const res = U24.tlsDeserializeBytes(bytes);
        switch (res) {
            .ok => |pair| {
                if (pair.remainder.len != 0) {
                    return U24Result { err: TlsError { TrailingData: {} } };
                }
                return U24Result { ok: pair.value };
            },
            .err => |e| return U24Result { err: e },
        }
    }
}
