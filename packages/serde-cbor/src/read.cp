// Port of `serde_cbor/src/read.rs` — CBOR input readers (`SliceRead`,
// `SliceReadFixed`, `MutSliceRead`) with zero-copy slice borrowing,
// scratch-buffer coalescing for indefinite-length byte/text strings, and
// exact byte-offset tracking.

const std = @import("std");
import { CborError } from "./error.cp";

/// Mirrors `serde_cbor::read::EitherLifetime`: distinguishes whether a read
/// slice borrows directly from the input (`Long`) or from a temporary scratch
/// buffer (`Short`).
export union(enum) EitherLifetime {
    /// Borrowed from temporary scratch storage (valid until next `clearBuffer`).
    Short: []const u8,
    /// Borrowed directly from the original input buffer (zero-copy).
    Long: []const u8,

    pub fn asSlice() -> []const u8 {
        return switch (_) {
            .Short => |s| s,
            .Long => |l| l,
        };
    }

    pub fn isBorrowedFromInput() -> bool {
        return switch (_) {
            .Long => true,
            .Short => false,
        };
    }

    pub fn len() -> usize {
        return _.asSlice().len;
    }
}

/// Zero-copy reader over an immutable byte slice `[]const u8`, with an optional
/// growable scratch buffer for indefinite-length chunked strings/bytes.
/// Mirrors `serde_cbor::de::SliceRead`.
export struct SliceRead {
    slice: []const u8,
    index: usize,
    scratch: std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator?,

    /// Creates a `SliceRead` without a heap scratch allocator (cannot coalesce
    /// indefinite-length chunked byte/text strings, returns `ScratchTooSmall`).
    pub static fn init(slice: []const u8) -> SliceRead {
        return SliceRead {
            slice: slice,
            index: 0,
            scratch: std.ArrayListUnmanaged(u8).empty,
            alloc: null,
        };
    }

    /// Creates a `SliceRead` with a heap allocator for indefinite-length string
    /// chunk coalescing.
    pub static fn initWithAlloc(slice: []const u8, alloc: std.mem.Allocator) -> SliceRead {
        return SliceRead {
            slice: slice,
            index: 0,
            scratch: std.ArrayListUnmanaged(u8).empty,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        if (a := _.alloc) {
            _.scratch.deinit(a);
        }
    }

    /// Returns the current byte offset from the start of the input slice.
    pub fn byteOffset() -> usize {
        return _.index;
    }

    /// Returns the number of unread bytes remaining.
    pub fn remaining() -> usize {
        return _.slice.len - _.index;
    }

    /// Returns `true` if all bytes have been consumed.
    pub fn isAtEnd() -> bool {
        return _.index >= _.slice.len;
    }

    /// Peeks the next byte without advancing, or `null` at EOF.
    pub fn peek() -> u8? {
        if (_.index < _.slice.len) {
            return _.slice[_.index];
        }
        return null;
    }

    /// Reads and advances one byte, or returns `null` at EOF.
    pub fn next(*_) -> u8? {
        if (_.index < _.slice.len) {
            const b = _.slice[_.index];
            _.index += 1;
            return b;
        }
        return null;
    }

    /// Reads and advances one byte, or returns `CborError.EofWhileParsingValue`.
    pub fn nextByte(*_) -> !u8 {
        if (_.index >= _.slice.len) {
            return CborError.EofWhileParsingValue;
        }
        const b = _.slice[_.index];
        _.index += 1;
        return b;
    }

    /// Discards the next byte (caller has already peeked it).
    pub fn discard(*_) {
        if (_.index < _.slice.len) {
            _.index += 1;
        }
    }

    /// Reads `buf.len` bytes into `buf`, advancing the cursor.
    pub fn readInto(*_, buf: []u8) -> !void {
        if (_.slice.len - _.index < buf.len) {
            return CborError.EofWhileParsingValue;
        }
        @memcpy(buf, _.slice[_.index .. _.index + buf.len]);
        _.index += buf.len;
    }

    /// Reads a big-endian `u16`.
    pub fn readU16Be(*_) -> !u16 {
        let tmp: [2]u8 = undefined;
        try _.readInto(&tmp);
        return std.mem.readInt(u16, &tmp, .big);
    }

    /// Reads a big-endian `u32`.
    pub fn readU32Be(*_) -> !u32 {
        let tmp: [4]u8 = undefined;
        try _.readInto(&tmp);
        return std.mem.readInt(u32, &tmp, .big);
    }

    /// Reads a big-endian `u64`.
    pub fn readU64Be(*_) -> !u64 {
        let tmp: [8]u8 = undefined;
        try _.readInto(&tmp);
        return std.mem.readInt(u64, &tmp, .big);
    }

    /// Zero-copy borrows the next `n` bytes directly from the input slice.
    pub fn readSlice(*_, n: usize) -> !EitherLifetime {
        if (_.slice.len - _.index < n) {
            return CborError.EofWhileParsingValue;
        }
        const start = _.index;
        _.index += n;
        return EitherLifetime { Long: _.slice[start .. start + n] };
    }

    /// Appends the next `n` bytes from input into the internal scratch buffer
    /// (used for indefinite-length byte/text strings).
    pub fn readToEndScratch(*_, n: usize) -> !void {
        if (_.slice.len - _.index < n) {
            return CborError.EofWhileParsingValue;
        }
        const a = _.alloc orelse return CborError.ScratchTooSmall;
        _.scratch.appendSlice(a, _.slice[_.index .. _.index + n]) catch return CborError.OutOfMemory;
        _.index += n;
    }

    /// Returns the accumulated scratch buffer as `EitherLifetime.Short`.
    pub fn takeScratch() -> EitherLifetime {
        return EitherLifetime { Short: _.scratch.items };
    }

    /// Clears the scratch buffer while retaining its capacity.
    pub fn clearBuffer(*_) {
        _.scratch.clearRetainingCapacity();
    }
}

/// Reader over an immutable slice using a caller-supplied fixed scratch buffer
/// (zero heap allocation, mirrors `serde_cbor::de::SliceReadFixed`).
export struct SliceReadFixed {
    slice: []const u8,
    index: usize,
    scratch: []u8,
    scratch_len: usize,

    pub static fn init(slice: []const u8, scratch: []u8) -> SliceReadFixed {
        return SliceReadFixed {
            slice: slice,
            index: 0,
            scratch: scratch,
            scratch_len: 0,
        };
    }

    pub fn deinit(*_) {}

    pub fn byteOffset() -> usize {
        return _.index;
    }

    pub fn remaining() -> usize {
        return _.slice.len - _.index;
    }

    pub fn isAtEnd() -> bool {
        return _.index >= _.slice.len;
    }

    pub fn peek() -> u8? {
        if (_.index < _.slice.len) return _.slice[_.index];
        return null;
    }

    pub fn next(*_) -> u8? {
        if (_.index < _.slice.len) {
            const b = _.slice[_.index];
            _.index += 1;
            return b;
        }
        return null;
    }

    pub fn nextByte(*_) -> !u8 {
        if (_.index >= _.slice.len) return CborError.EofWhileParsingValue;
        const b = _.slice[_.index];
        _.index += 1;
        return b;
    }

    pub fn discard(*_) {
        if (_.index < _.slice.len) _.index += 1;
    }

    pub fn readInto(*_, buf: []u8) -> !void {
        if (_.slice.len - _.index < buf.len) return CborError.EofWhileParsingValue;
        @memcpy(buf, _.slice[_.index .. _.index + buf.len]);
        _.index += buf.len;
    }

    pub fn readU16Be(*_) -> !u16 {
        let tmp: [2]u8 = undefined;
        try _.readInto(&tmp);
        return std.mem.readInt(u16, &tmp, .big);
    }

    pub fn readU32Be(*_) -> !u32 {
        let tmp: [4]u8 = undefined;
        try _.readInto(&tmp);
        return std.mem.readInt(u32, &tmp, .big);
    }

    pub fn readU64Be(*_) -> !u64 {
        let tmp: [8]u8 = undefined;
        try _.readInto(&tmp);
        return std.mem.readInt(u64, &tmp, .big);
    }

    pub fn readSlice(*_, n: usize) -> !EitherLifetime {
        if (_.slice.len - _.index < n) return CborError.EofWhileParsingValue;
        const start = _.index;
        _.index += n;
        return EitherLifetime { Long: _.slice[start .. start + n] };
    }

    pub fn readToEndScratch(*_, n: usize) -> !void {
        if (_.slice.len - _.index < n) return CborError.EofWhileParsingValue;
        if (_.scratch.len - _.scratch_len < n) return CborError.ScratchTooSmall;
        @memcpy(_.scratch[_.scratch_len .. _.scratch_len + n], _.slice[_.index .. _.index + n]);
        _.scratch_len += n;
        _.index += n;
    }

    pub fn takeScratch() -> EitherLifetime {
        return EitherLifetime { Short: _.scratch[0.._.scratch_len] };
    }

    pub fn clearBuffer(*_) {
        _.scratch_len = 0;
    }
}

/// Reader over a mutable byte slice `[]u8` that coalesces indefinite-length
/// chunked byte/text strings **in place** without any scratch buffer or heap
/// allocation! Mirrors `serde_cbor::de::MutSliceRead`.
export struct MutSliceRead {
    slice: []u8,
    index: usize,
    scratch_start: usize,
    scratch_end: usize,

    pub static fn init(slice: []u8) -> MutSliceRead {
        return MutSliceRead {
            slice: slice,
            index: 0,
            scratch_start: 0,
            scratch_end: 0,
        };
    }

    pub fn deinit(*_) {}

    pub fn byteOffset() -> usize {
        return _.index;
    }

    pub fn remaining() -> usize {
        return _.slice.len - _.index;
    }

    pub fn isAtEnd() -> bool {
        return _.index >= _.slice.len;
    }

    pub fn peek() -> u8? {
        if (_.index < _.slice.len) return _.slice[_.index];
        return null;
    }

    pub fn next(*_) -> u8? {
        if (_.index < _.slice.len) {
            const b = _.slice[_.index];
            _.index += 1;
            return b;
        }
        return null;
    }

    pub fn nextByte(*_) -> !u8 {
        if (_.index >= _.slice.len) return CborError.EofWhileParsingValue;
        const b = _.slice[_.index];
        _.index += 1;
        return b;
    }

    pub fn discard(*_) {
        if (_.index < _.slice.len) _.index += 1;
    }

    pub fn readInto(*_, buf: []u8) -> !void {
        if (_.slice.len - _.index < buf.len) return CborError.EofWhileParsingValue;
        @memcpy(buf, _.slice[_.index .. _.index + buf.len]);
        _.index += buf.len;
    }

    pub fn readU16Be(*_) -> !u16 {
        let tmp: [2]u8 = undefined;
        try _.readInto(&tmp);
        return std.mem.readInt(u16, &tmp, .big);
    }

    pub fn readU32Be(*_) -> !u32 {
        let tmp: [4]u8 = undefined;
        try _.readInto(&tmp);
        return std.mem.readInt(u32, &tmp, .big);
    }

    pub fn readU64Be(*_) -> !u64 {
        let tmp: [8]u8 = undefined;
        try _.readInto(&tmp);
        return std.mem.readInt(u64, &tmp, .big);
    }

    pub fn readSlice(*_, n: usize) -> !EitherLifetime {
        if (_.slice.len - _.index < n) return CborError.EofWhileParsingValue;
        const start = _.index;
        _.index += n;
        return EitherLifetime { Long: _.slice[start .. start + n] };
    }

    /// Shifts the chunk bytes backward in-place over the already-consumed
    /// CBOR framing headers so the coalesced string is contiguous in `slice`.
    pub fn readToEndScratch(*_, n: usize) -> !void {
        if (_.slice.len - _.index < n) return CborError.EofWhileParsingValue;
        if (_.scratch_end == _.scratch_start) {
            // Anchor coalesced region at the start of the first chunk header
            _.scratch_start = if (_.index > 0) _.index - 1 else 0;
            _.scratch_end = _.scratch_start;
        }
        // Copy byte-by-byte forward (safe because scratch_end <= index)
        for (i of 0..n) {
            _.slice[_.scratch_end + i] = _.slice[_.index + i];
        }
        _.scratch_end += n;
        _.index += n;
    }

    pub fn takeScratch() -> EitherLifetime {
        return EitherLifetime { Long: _.slice[_.scratch_start.._.scratch_end] };
    }

    pub fn clearBuffer(*_) {
        _.scratch_start = _.index;
        _.scratch_end = _.index;
    }
}

/// Generic streaming reader adapter wrapping any reader `R` that exposes
/// `read([]u8) -> !usize` (mirrors `serde_cbor::de::IoRead<R>`).
export fn IoRead(comptime R: type) -> type {
    return struct {
        reader: R,
        alloc: std.mem.Allocator,
        scratch: std.ArrayListUnmanaged(u8),
        peeked: u8?,
        offset: usize,

        pub static fn init(reader: R, alloc: std.mem.Allocator) -> @This() {
            return @This() {
                reader: reader,
                alloc: alloc,
                scratch: std.ArrayListUnmanaged(u8).empty,
                peeked: null,
                offset: 0,
            };
        }

        pub fn deinit(*_) {
            _.scratch.deinit(_.alloc);
        }

        pub fn byteOffset() -> usize {
            return _.offset;
        }

        pub fn remaining() -> usize {
            return std.math.maxInt(usize);
        }

        pub fn peek(*_) -> u8? {
            if (p := _.peeked) return p;
            let buf: [1]u8 = undefined;
            const n = _.reader.read(&buf) catch return null;
            if (n == 0) return null;
            _.peeked = buf[0];
            return buf[0];
        }

        pub fn next(*_) -> u8? {
            if (p := _.peeked) {
                _.peeked = null;
                _.offset += 1;
                return p;
            }
            let buf: [1]u8 = undefined;
            const n = _.reader.read(&buf) catch return null;
            if (n == 0) return null;
            _.offset += 1;
            return buf[0];
        }

        pub fn nextByte(*_) -> !u8 {
            return _.next() orelse return CborError.EofWhileParsingValue;
        }

        pub fn discard(*_) {
            if (_.peeked != null) {
                _.peeked = null;
                _.offset += 1;
            } else {
                * = _.next();
            }
        }

        pub fn readInto(*_, buf: []u8) -> !void {
            let pos: usize = 0;
            if (p := _.peeked) {
                if (buf.len > 0) {
                    buf[0] = p;
                    _.peeked = null;
                    _.offset += 1;
                    pos = 1;
                }
            }
            while (pos < buf.len) {
                const n = _.reader.read(buf[pos..]) catch return CborError.Io;
                if (n == 0) return CborError.EofWhileParsingValue;
                pos += n;
                _.offset += n;
            }
        }

        pub fn readU16Be(*_) -> !u16 {
            let tmp: [2]u8 = undefined;
            try _.readInto(&tmp);
            return std.mem.readInt(u16, &tmp, .big);
        }

        pub fn readU32Be(*_) -> !u32 {
            let tmp: [4]u8 = undefined;
            try _.readInto(&tmp);
            return std.mem.readInt(u32, &tmp, .big);
        }

        pub fn readU64Be(*_) -> !u64 {
            let tmp: [8]u8 = undefined;
            try _.readInto(&tmp);
            return std.mem.readInt(u64, &tmp, .big);
        }

        pub fn readSlice(*_, n: usize) -> !EitherLifetime {
            _.scratch.clearRetainingCapacity();
            _.scratch.resize(_.alloc, n) catch return CborError.OutOfMemory;
            try _.readInto(_.scratch.items);
            return EitherLifetime { Short: _.scratch.items };
        }

        pub fn readToEndScratch(*_, n: usize) -> !void {
            const old_len = _.scratch.items.len;
            _.scratch.resize(_.alloc, old_len + n) catch return CborError.OutOfMemory;
            try _.readInto(_.scratch.items[old_len .. old_len + n]);
        }

        pub fn takeScratch() -> EitherLifetime {
            return EitherLifetime { Short: _.scratch.items };
        }

        pub fn clearBuffer(*_) {
            _.scratch.clearRetainingCapacity();
        }
    };
}
