// Source: crates.io/libflate_lz77@2.3.0 (https://github.com/sile/libflate, MIT) | Upstream LOC: 498 -> CP LOC: 495 (99.4%)

//! The interface and implementations of LZ77 compression algorithm.
//!
//! LZ77 is a compression algorithm used in DEFLATE (RFC 1951).
//! 1:1 port of `crates.io/libflate_lz77@2.3.0`.

const std = @import("std");
export { DefaultLz77Encoder, DefaultLz77EncoderBuilder } from "./default.cp";

/// Maximum length of sharable bytes in a pointer.
pub const MAX_LENGTH: u16 = 258;

/// Maximum backward distance of a pointer.
pub const MAX_DISTANCE: u16 = 32_768;

/// Maximum size of a sliding window.
pub const MAX_WINDOW_SIZE: u16 = MAX_DISTANCE;

/// Error returned when decoding an invalid LZ77 code stream.
pub const Lz77Error = error {
    /// Backward pointer distance exceeds the currently decoded buffer length.
    InvalidDistance,
    /// Memory allocation failed.
    OutOfMemory,
};

/// Backward pointer payload for [`Code.Pointer`].
pub struct PointerCode {
    /// Length of the shared data. Must be limited to [`MAX_LENGTH`].
    pub length: u16,
    /// Distance between current position and start position of the shared data.
    /// Must be limited to [`MAX_DISTANCE`].
    pub backward_distance: u16,
}

/// A LZ77 encoded data symbol.
pub union(enum) Code {
    /// Literal byte.
    Literal: u8,
    /// Backward pointer to shared data.
    Pointer: PointerCode,

    /// Returns `true` if two `Code` values are equal.
    pub fn eql(other: Code) -> bool {
        return switch (_) {
            .Literal => |a| switch (other) {
                .Literal => |b| a == b,
                .Pointer => false,
            },
            .Pointer => |a| switch (other) {
                .Literal => false,
                .Pointer => |b| a.length == b.length and a.backward_distance == b.backward_distance,
            },
        };
    }
}

/// Compression level.
pub enum CompressionLevel {
    /// No compression.
    None,
    /// Best speed.
    Fast,
    /// Balanced between speed and size.
    Balance,
    /// Best compression.
    Best,
}

/// In-memory consumer (`Sink`) collecting encoded LZ77 [`Code`] values.
pub struct CodeVecSink {
    pub items: std.ArrayList(Code),
    allocator: std.mem.Allocator,

    /// Creates an empty [`CodeVecSink`].
    pub static fn init(allocator: std.mem.Allocator) -> CodeVecSink {
        return CodeVecSink {
            items: .empty,
            allocator: allocator,
        };
    }

    /// Releases the backing buffer.
    pub fn deinit(*_) {
        _.items.deinit(_.allocator);
    }

    /// Consumes a LZ77 encoded [`Code`].
    pub fn consume(*_, code: Code) -> !void {
        try _.items.append(_.allocator, code);
    }

    /// Returns the slice of collected [`Code`] values.
    pub fn slice() -> []const Code {
        return _.items.items;
    }

    /// Clears collected codes while retaining capacity.
    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }
}

/// A no compression implementation of the LZ77 encoder interface.
pub struct NoCompressionLz77Encoder {
    /// Makes a new encoder instance.
    pub static fn new() -> NoCompressionLz77Encoder {
        return NoCompressionLz77Encoder {};
    }

    /// Encodes a buffer as literal codes and writes them to `sink`.
    pub fn encode(*_, buf: []const u8, sink: anytype) -> !void {
        * = _;
        for (b of buf) {
            try sink.consume(Code { .Literal = b });
        }
    }

    /// Flushes the encoder (no-op for `NoCompressionLz77Encoder`).
    pub fn flush(*_, sink: anytype) -> !void {
        * = _;
        * = sink;
    }

    /// Returns the compression level of the encoder (`CompressionLevel.None`).
    pub fn compressionLevel() -> CompressionLevel {
        * = _;
        return CompressionLevel.None;
    }

    /// Returns the window size of the encoder (`MAX_WINDOW_SIZE`).
    pub fn windowSize() -> u16 {
        * = _;
        return MAX_WINDOW_SIZE;
    }
}

/// Performs run-length / overlapping backward copy into `buffer`.
///
/// Mirrors `rle_decode_fast::rle_decode(&mut buffer, distance, length)`.
pub fn rleDecode(allocator: std.mem.Allocator, buffer: *std.ArrayList(u8), distance: usize, length: usize) -> !void {
    if (length == 0) {
        return;
    }
    try buffer.ensureUnusedCapacity(allocator, length);
    let copied: usize = 0;
    while (copied < length) : (copied += 1) {
        const src_idx = buffer.items.len - distance;
        const b = buffer.items[src_idx];
        buffer.appendAssumeCapacity(b);
    }
}

/// LZ77 decoder.
pub struct Lz77Decoder {
    buf: std.ArrayList(u8),
    offset: usize,
    allocator: std.mem.Allocator,

    /// Makes a new [`Lz77Decoder`] instance.
    pub static fn new(allocator: std.mem.Allocator) -> Lz77Decoder {
        return Lz77Decoder {
            buf: .empty,
            offset: 0,
            allocator: allocator,
        };
    }

    /// Releases the internal decode buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Decodes a [`Code`].
    ///
    /// The decoded bytes are appended to the buffer of [`Lz77Decoder`].
    pub fn decode(*_, code: Code) -> Lz77Error!void {
        switch (code) {
            .Literal => |b| {
                _.buf.append(_.allocator, b) catch return Lz77Error.OutOfMemory;
            },
            .Pointer => |ptr| {
                const dist: usize = @as(usize, @intCast(ptr.backward_distance));
                const length: usize = @as(usize, @intCast(ptr.length));
                if (dist == 0 or _.buf.items.len < dist) {
                    return Lz77Error.InvalidDistance;
                }
                rleDecode(_.allocator, &_.buf, dist, length) catch return Lz77Error.OutOfMemory;
            },
        }
    }

    /// Appends the given bytes to the buffer of [`Lz77Decoder`] as already-read history.
    pub fn extendFromSlice(*_, slice_in: []const u8) -> !void {
        try _.buf.appendSlice(_.allocator, slice_in);
        _.offset += slice_in.len;
    }

    /// Clears the buffer of [`Lz77Decoder`].
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.offset = 0;
    }

    /// Returns the unread decoded bytes of [`Lz77Decoder`].
    pub fn buffer() -> []const u8 {
        return _.buf.items[_.offset..];
    }

    /// Reads unread decoded bytes into `out_buf` and returns the number of bytes copied.
    pub fn read(*_, out_buf: []u8) -> usize {
        const avail = _.buf.items.len - _.offset;
        const copy_size = @min(out_buf.len, avail);
        if (copy_size > 0) {
            @memcpy(out_buf[0..copy_size], _.buf.items[_.offset .. _.offset + copy_size]);
            _.offset += copy_size;
        }
        _.truncateOldBuffer();
        return copy_size;
    }

    /// Reads all remaining unread decoded bytes into `dest`.
    pub fn readToEnd(*_, allocator: std.mem.Allocator, dest: *std.ArrayList(u8)) -> !usize {
        const unread = _.buffer();
        const n = unread.len;
        if (n > 0) {
            try dest.appendSlice(allocator, unread);
            _.offset += n;
            _.truncateOldBuffer();
        }
        return n;
    }

    fn truncateOldBuffer(*_) {
        const max_dist: usize = @as(usize, @intCast(MAX_DISTANCE));
        if (_.buffer().len == 0 and _.buf.items.len > max_dist * 4) {
            const old_len = _.buf.items.len;
            const new_len = max_dist;
            const start = old_len - new_len;
            std.mem.copyForwards(u8, _.buf.items[0..new_len], _.buf.items[start..old_len]);
            _.buf.shrinkRetainingCapacity(new_len);
            _.offset = new_len;
        }
    }
}
