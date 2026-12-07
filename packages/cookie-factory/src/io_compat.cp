// IO compatibility layer for cookie-factory (SliceWriter, Cursor, VecWriter, SeekFrom)
// Mirrors crates.io/cookie-factory@0.3.3 `src/io_compat.rs` and `std::io` writer adapters.
const std = @import("std");

/// Error set for cookie-factory generator and IO operations.
pub const GenError = error {
    /// Output buffer does not have enough remaining capacity.
    BufferTooSmall,
    /// Reserved buffer region was not completely filled.
    BufferTooBig,
    /// Requested seek or offset is out of bounds or negative.
    InvalidOffset,
    /// Underlying IO writer returned an error.
    IoError,
    /// Custom user-defined serializer error.
    CustomError,
    /// Generator or operation is not yet implemented.
    NotYetImplemented,
    /// Heap allocation failed.
    OutOfMemory,
};

/// Detailed error diagnostics capturing byte counts or custom codes alongside `GenError`.
pub const GenErrorDetail = union(enum) {
    /// Input buffer is too small; payload is the number of missing bytes.
    buffer_too_small: usize,
    /// Reserved slice was too big; payload is the number of unfilled bytes.
    buffer_too_big: usize,
    /// Invalid offset or seek target.
    invalid_offset,
    /// Underlying IO error.
    io_error,
    /// Custom user error code.
    custom_error: u32,
    /// Not yet implemented.
    not_yet_implemented,

    /// Convert a `GenErrorDetail` to its corresponding `GenError`.
    pub fn toError(): GenError {
        return switch (_.*) {
            .buffer_too_small => GenError.BufferTooSmall,
            .buffer_too_big => GenError.BufferTooBig,
            .invalid_offset => GenError.InvalidOffset,
            .io_error => GenError.IoError,
            .custom_error => GenError.CustomError,
            .not_yet_implemented => GenError.NotYetImplemented,
        };
    }
};

/// Enumeration of possible methods to seek within a stream or cursor.
pub const SeekFrom = union(enum) {
    /// Seek to an absolute byte offset from the start of the stream.
    start: u64,
    /// Seek to an offset relative to the end of the stream.
    end: i64,
    /// Seek to an offset relative to the current cursor position.
    current: i64,
};

/// Fixed-capacity slice writer mirroring Rust `&mut [u8]: Write + Skip + BackToTheBuffer`.
/// Tracks the remaining unwritten tail slice; each `write` advances the slice head.
pub struct SliceWriter {
    pub slice: []u8,

    /// Wrap a mutable byte slice as a `SliceWriter`.
    pub static fn init(buf: []u8): SliceWriter {
        return SliceWriter { slice: buf };
    }

    /// Returns the number of remaining writable bytes.
    pub fn remaining(): usize {
        return _.slice.len;
    }

    /// Returns true if no writable capacity remains.
    pub fn isEmpty(): bool {
        return _.slice.len == 0;
    }

    /// Write as many bytes from `data` as fit into the remaining slice.
    /// Returns the number of bytes written (short write if buffer is smaller than `data.len`).
    pub fn write(*_, data: []const u8): GenError!usize {
        const amt = @min(data.len, _.slice.len);
        if (amt > 0) {
            @memcpy(_.slice[0..amt], data[0..amt]);
            _.slice = _.slice[amt..];
        }
        return amt;
    }

    /// Write all bytes of `data`, returning `GenError.BufferTooSmall` if insufficient space.
    pub fn writeAll(*_, data: []const u8): GenError!void {
        if (_.slice.len < data.len) {
            return GenError.BufferTooSmall;
        }
        if (data.len > 0) {
            @memcpy(_.slice[0..data.len], data);
            _.slice = _.slice[data.len..];
        }
    }

    /// Flush is a no-op for in-memory slices.
    pub fn flush(*_): GenError!void {}

    /// Advance past `len` bytes without modifying them.
    pub fn skip(*_, len: usize): GenError!void {
        if (_.slice.len < len) {
            return GenError.BufferTooSmall;
        }
        _.slice = _.slice[len..];
    }

    /// Split off `reserved` bytes from the front of the remaining slice for later backfill.
    pub fn splitAt(*_, reserved: usize): GenError![]u8 {
        if (_.slice.len < reserved) {
            return GenError.BufferTooSmall;
        }
        const head = _.slice[0..reserved];
        _.slice = _.slice[reserved..];
        return head;
    }
}

/// In-memory seekable cursor over a fixed mutable byte slice.
/// Mirrors `std::io::Cursor<&mut [u8]>` / `io_compat::Cursor<&mut [u8]>`.
pub struct Cursor {
    pub inner: []u8,
    pub pos: u64 = 0,

    /// Create a new `Cursor` positioned at byte 0 of `inner`.
    pub static fn init(inner: []u8): Cursor {
        return Cursor { inner: inner, pos: 0 };
    }

    /// Return a read-only view of the full underlying buffer.
    pub fn getRef(): []const u8 {
        return _.inner;
    }

    /// Return a mutable view of the full underlying buffer.
    pub fn getMut(*_): []u8 {
        return _.inner;
    }

    /// Return the slice written so far (`inner[0..pos]`).
    pub fn written(): []const u8 {
        const p: usize = @min(@as(usize, @intCast(_.pos)), _.inner.len);
        return _.inner[0..p];
    }

    /// Return the current cursor position.
    pub fn position(): u64 {
        return _.pos;
    }

    /// Set the current cursor position.
    pub fn setPosition(*_, pos: u64) {
        _.pos = pos;
    }

    /// Return the current stream position (matching `std::io::Seek::stream_position`).
    pub fn streamPosition(): GenError!u64 {
        return _.pos;
    }

    /// Seek to a new position relative to start, end, or current offset.
    pub fn seek(*_, style: SeekFrom): GenError!u64 {
        const base: i128 = switch (style) {
            .start => |n| {
                _.pos = n;
                return _.pos;
            },
            .end => |n| @as(i128, @intCast(_.inner.len)) + @as(i128, n),
            .current => |n| @as(i128, @intCast(_.pos)) + @as(i128, n),
        };
        if (base < 0) {
            return GenError.InvalidOffset;
        }
        _.pos = @as(u64, @intCast(base));
        return _.pos;
    }

    /// Write bytes at the current cursor position, advancing `pos`.
    pub fn write(*_, data: []const u8): GenError!usize {
        const p: usize = @min(@as(usize, @intCast(_.pos)), _.inner.len);
        const rem = _.inner.len - p;
        const amt = @min(rem, data.len);
        if (amt > 0) {
            @memcpy(_.inner[p .. p + amt], data[0..amt]);
            _.pos += @as(u64, amt);
        }
        return amt;
    }

    /// Write all bytes at the current cursor position, or fail with `BufferTooSmall`.
    pub fn writeAll(*_, data: []const u8): GenError!void {
        const p: usize = @min(@as(usize, @intCast(_.pos)), _.inner.len);
        const rem = _.inner.len - p;
        if (rem < data.len) {
            return GenError.BufferTooSmall;
        }
        if (data.len > 0) {
            @memcpy(_.inner[p .. p + data.len], data);
            _.pos += @as(u64, data.len);
        }
    }

    /// Flush is a no-op for in-memory cursors.
    pub fn flush(*_): GenError!void {}

    /// Skip `len` bytes forward, returning `BufferTooSmall` if past end of buffer.
    pub fn skip(*_, len: usize): GenError!void {
        const p: usize = @min(@as(usize, @intCast(_.pos)), _.inner.len);
        const rem = _.inner.len - p;
        if (rem < len) {
            return GenError.BufferTooSmall;
        }
        _.pos += @as(u64, len);
    }
}

/// Growable heap-backed byte buffer writer mirroring Rust `Vec<u8>: Write + BackToTheBuffer`.
pub struct VecWriter {
    pub allocator: std.mem.Allocator,
    pub buf: std.ArrayList(u8),

    /// Initialize an empty `VecWriter`.
    pub static fn init(allocator: std.mem.Allocator): VecWriter {
        return VecWriter { allocator: allocator, buf: .empty };
    }

    /// Initialize a `VecWriter` with pre-allocated capacity.
    pub static fn withCapacity(allocator: std.mem.Allocator, cap: usize): GenError!VecWriter {
        let buf: std.ArrayList(u8) = .empty;
        buf.ensureTotalCapacity(allocator, cap) catch return GenError.OutOfMemory;
        return VecWriter { allocator: allocator, buf: buf };
    }

    /// Free the underlying buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Return the currently written bytes.
    pub fn items(): []const u8 {
        return _.buf.items;
    }

    /// Transfer ownership of the accumulated bytes to the caller.
    pub fn toOwnedSlice(*_): GenError![]u8 {
        return _.buf.toOwnedSlice(_.allocator) catch return GenError.OutOfMemory;
    }

    /// Append `data` to the growable buffer.
    pub fn write(*_, data: []const u8): GenError!usize {
        _.buf.appendSlice(_.allocator, data) catch return GenError.OutOfMemory;
        return data.len;
    }

    /// Append all of `data` to the growable buffer.
    pub fn writeAll(*_, data: []const u8): GenError!void {
        _.buf.appendSlice(_.allocator, data) catch return GenError.OutOfMemory;
    }

    /// Flush is a no-op for in-memory `VecWriter`.
    pub fn flush(*_): GenError!void {}

    /// Reserve `len` zeroed bytes at the end of the buffer and return the starting index.
    pub fn reserveZeros(*_, len: usize): GenError!usize {
        const start = _.buf.items.len;
        _.buf.appendNTimes(_.allocator, 0, len) catch return GenError.OutOfMemory;
        return start;
    }

    /// Copy `data` into a previously reserved range `[start .. start + data.len]`.
    pub fn patchRange(*_, start: usize, data: []const u8): GenError!void {
        if (start + data.len > _.buf.items.len) {
            return GenError.InvalidOffset;
        }
        @memcpy(_.buf.items[start .. start + data.len], data);
    }
}
