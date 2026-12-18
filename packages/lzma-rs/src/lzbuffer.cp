//! LZ sliding-window and accumulating output buffers for LZMA / LZMA2 decompression.

const std = @import("std");
import { Error } from "./error.cp";
import { ByteSink } from "./util.cp";

/// An accumulating buffer for LZ sequences used by LZMA2 decoding.
/// Keeps all bytes since the last dictionary reset in memory and flushes on reset/finish.
pub struct LzAccumBuffer {
    allocator: std.mem.Allocator,
    stream: *ByteSink,
    buf: std.ArrayListUnmanaged(u8),
    memlimit: usize,
    total_len: usize,

    pub static fn fromStream(allocator: std.mem.Allocator, stream: *ByteSink, memlimit: usize) -> LzAccumBuffer {
        return LzAccumBuffer {
            allocator: allocator,
            stream: stream,
            buf: std.ArrayListUnmanaged(u8).empty,
            memlimit: memlimit,
            total_len: 0,
        };
    }

    pub fn len() -> usize {
        return _.total_len;
    }

    /// Append raw uncompressed bytes (used by LZMA2 uncompressed chunks).
    pub fn appendBytes(*_, data: []const u8) -> anyerror!void {
        if (_.total_len + data.len > _.memlimit) {
            return error.LzmaError;
        }
        _.buf.appendSlice(_.allocator, data) catch return error.OutOfMemory;
        _.total_len += data.len;
    }

    /// Flush buffered bytes to the output sink and reset the dictionary.
    pub fn reset(*_) -> anyerror!void {
        try _.stream.writeAll(_.buf.items);
        _.buf.clearRetainingCapacity();
        _.total_len = 0;
    }

    /// Retrieve the last byte or return `lit` if empty.
    pub fn lastOr(lit: u8) -> u8 {
        const buf_len = _.buf.items.len;
        if (buf_len == 0) {
            return lit;
        }
        return _.buf.items[buf_len - 1];
    }

    /// Retrieve the `dist`-th last byte (1-indexed).
    pub fn lastN(dist: usize) -> anyerror!u8 {
        const buf_len = _.buf.items.len;
        if (dist == 0 or dist > buf_len) {
            return error.LzmaError;
        }
        return _.buf.items[buf_len - dist];
    }

    /// Append a single literal byte.
    pub fn appendLiteral(*_, lit: u8) -> anyerror!void {
        const new_len = _.total_len + 1;
        if (new_len > _.memlimit) {
            return error.LzmaError;
        }
        _.buf.append(_.allocator, lit) catch return error.OutOfMemory;
        _.total_len = new_len;
    }

    /// Copy an LZ match sequence `(match_len, dist)` from inside the buffer.
    pub fn appendLz(*_, match_len: usize, dist: usize) -> anyerror!void {
        const buf_len = _.buf.items.len;
        if (dist == 0 or dist > buf_len) {
            return error.LzmaError;
        }
        if (_.total_len + match_len > _.memlimit) {
            return error.LzmaError;
        }
        let offset = buf_len - dist;
        let i: usize = 0;
        while (i < match_len) {
            const x = _.buf.items[offset];
            _.buf.append(_.allocator, x) catch return error.OutOfMemory;
            offset += 1;
            i += 1;
        }
        _.total_len += match_len;
    }

    /// Flush any remaining buffered bytes to the output sink and release internal memory.
    pub fn finish(*_) -> anyerror!void {
        try _.stream.writeAll(_.buf.items);
        _.buf.deinit(_.allocator);
    }

    /// Release internal memory without flushing.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }
}

/// A circular sliding-window dictionary buffer for LZMA decoding.
/// Dynamically grows up to `min(dict_size, memlimit)` and flushes whenever the cursor wraps.
pub struct LzCircularBuffer {
    allocator: std.mem.Allocator,
    stream: *ByteSink,
    buf: std.ArrayListUnmanaged(u8),
    dict_size: usize,
    memlimit: usize,
    cursor: usize,
    total_len: usize,

    pub static fn fromStream(
        allocator: std.mem.Allocator,
        stream: *ByteSink,
        dict_size: usize,
        memlimit: usize,
    ) -> LzCircularBuffer {
        return LzCircularBuffer {
            allocator: allocator,
            stream: stream,
            buf: std.ArrayListUnmanaged(u8).empty,
            dict_size: dict_size,
            memlimit: memlimit,
            cursor: 0,
            total_len: 0,
        };
    }

    pub fn len() -> usize {
        return _.total_len;
    }

    fn get(index: usize) -> u8 {
        if (index < _.buf.items.len) {
            return _.buf.items[index];
        }
        return 0;
    }

    fn set(*_, index: usize, value: u8) -> anyerror!void {
        const new_len = index + 1;
        if (_.buf.items.len < new_len) {
            if (new_len <= _.memlimit) {
                const old_len = _.buf.items.len;
                _.buf.resize(_.allocator, new_len) catch return error.OutOfMemory;
                @memset(_.buf.items[old_len..new_len], 0);
            } else {
                return error.LzmaError;
            }
        }
        _.buf.items[index] = value;
    }

    /// Retrieve the last byte or return `lit` if no bytes have been emitted yet.
    pub fn lastOr(lit: u8) -> u8 {
        if (_.total_len == 0) {
            return lit;
        }
        return _.get((_.dict_size + _.cursor - 1) % _.dict_size);
    }

    /// Retrieve the `dist`-th last byte (1-indexed).
    pub fn lastN(dist: usize) -> anyerror!u8 {
        if (dist == 0 or dist > _.dict_size or dist > _.total_len) {
            return error.LzmaError;
        }
        const offset = (_.dict_size + _.cursor - dist) % _.dict_size;
        return _.get(offset);
    }

    /// Append a single literal byte, flushing to the output sink when the window fills.
    pub fn appendLiteral(*_, lit: u8) -> anyerror!void {
        try _.set(_.cursor, lit);
        _.cursor += 1;
        _.total_len += 1;

        if (_.cursor == _.dict_size) {
            try _.stream.writeAll(_.buf.items);
            _.cursor = 0;
        }
    }

    /// Copy an LZ match sequence `(match_len, dist)` from inside the circular buffer.
    pub fn appendLz(*_, match_len: usize, dist: usize) -> anyerror!void {
        if (dist == 0 or dist > _.dict_size or dist > _.total_len) {
            return error.LzmaError;
        }
        let offset = (_.dict_size + _.cursor - dist) % _.dict_size;
        let i: usize = 0;
        while (i < match_len) {
            const x = _.get(offset);
            try _.appendLiteral(x);
            offset += 1;
            if (offset == _.dict_size) {
                offset = 0;
            }
            i += 1;
        }
    }

    /// Flush remaining buffered bytes up to `cursor` and release internal memory.
    pub fn finish(*_) -> anyerror!void {
        if (_.cursor > 0) {
            try _.stream.writeAll(_.buf.items[0.._.cursor]);
        }
        _.buf.deinit(_.allocator);
    }

    /// Release internal memory without flushing.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }
}

/// Unified LZ output buffer dispatching cleanly to either `LzAccumBuffer` or `LzCircularBuffer`.
pub const LzBuffer = union(enum) {
    Accum: LzAccumBuffer,
    Circular: LzCircularBuffer,

    pub fn len() -> usize {
        return switch (_) {
            .Accum => |a| a.len(),
            .Circular => |c| c.len(),
        };
    }

    pub fn lastOr(lit: u8) -> u8 {
        return switch (_) {
            .Accum => |a| a.lastOr(lit),
            .Circular => |c| c.lastOr(lit),
        };
    }

    pub fn lastN(dist: usize) -> anyerror!u8 {
        return switch (_) {
            .Accum => |a| a.lastN(dist),
            .Circular => |c| c.lastN(dist),
        };
    }

    pub fn appendLiteral(*_, lit: u8) -> anyerror!void {
        switch (_) {
            .Accum => |*a| try a.appendLiteral(lit),
            .Circular => |*c| try c.appendLiteral(lit),
        }
    }

    pub fn appendLz(*_, match_len: usize, dist: usize) -> anyerror!void {
        switch (_) {
            .Accum => |*a| try a.appendLz(match_len, dist),
            .Circular => |*c| try c.appendLz(match_len, dist),
        }
    }

    pub fn finish(*_) -> anyerror!void {
        switch (_) {
            .Accum => |*a| try a.finish(),
            .Circular => |*c| try c.finish(),
        }
    }

    pub fn deinit(*_) {
        switch (_) {
            .Accum => |*a| a.deinit(),
            .Circular => |*c| c.deinit(),
        }
    }
};
