// Line-buffered multi-metric writer (`cadence::io::MultiLineWriter`).
// Batches newline-delimited StatsD metrics into a fixed-capacity buffer and
// flushes to the underlying byte sink without ever splitting a metric across flushes.

const std = @import("std");
import { CadenceError } from "./types.cp";

/// Polymorphic byte-slice writer interface used by `MultiLineWriter`.
pub struct ByteWriter {
    pub ctx: *anyopaque,
    pub write_fn: *const fn (ctx: *anyopaque, data: []const u8) CadenceError!usize,
    pub flush_fn: *const fn (ctx: *anyopaque) CadenceError!void,

    pub fn write(data: []const u8): CadenceError!usize {
        return _.write_fn(_.ctx, data);
    }

    pub fn flush(): CadenceError!void {
        try _.flush_fn(_.ctx);
    }
}

/// Buffers multiple newline-delimited metrics up to `cap` bytes before flushing.
/// Guarantees that a single metric is never split across two datagrams unless
/// the metric itself exceeds `cap` (in which case the buffer is flushed first
/// and the oversized metric is written directly to the underlying writer).
pub struct MultiLineWriter {
    allocator: std.mem.Allocator,
    inner: ByteWriter,
    buf: []u8,
    pos: usize,
    total_written: u64,
    flush_count: u64,

    pub static fn init(alloc: std.mem.Allocator, inner: ByteWriter, buf_cap: usize): !MultiLineWriter {
        const cap = if (buf_cap == 0) 512 else buf_cap;
        const buf = try unsafe { alloc.alloc(u8, cap) };
        return MultiLineWriter{
            .allocator = alloc,
            .inner = inner,
            .buf = buf,
            .pos = 0,
            .total_written = 0,
            .flush_count = 0,
        };
    }

    /// Returns the configured buffer capacity in bytes.
    pub fn capacity(): usize {
        return _.buf.len;
    }

    /// Returns the number of bytes currently buffered waiting to be flushed.
    pub fn bufferedLen(): usize {
        return _.pos;
    }

    /// Returns remaining free space in the internal buffer.
    pub fn remainingCapacity(): usize {
        return _.buf.len - _.pos;
    }

    /// Returns the currently buffered byte slice (read-only view).
    pub fn bufferedBytes(): []const u8 {
        return _.buf[0.._.pos];
    }

    /// Returns cumulative bytes flushed to the inner writer.
    pub fn totalBytesWritten(): u64 {
        return _.total_written;
    }

    /// Returns total number of flushes performed.
    pub fn flushCount(): u64 {
        return _.flush_count;
    }

    /// Writes `data` (expected to be a single complete line or metric).
    /// If `data.len` does not fit in the remaining buffer space, the existing
    /// buffer is flushed first. If `data.len >= capacity`, it is written directly.
    pub fn write(*_, data: []const u8): CadenceError!usize {
        if (data.len == 0) return 0;

        if (data.len >= _.buf.len) {
            if (_.pos > 0) {
                try _.flushBuffer();
            }
            const n = try _.inner.write(data);
            _.total_written += n;
            return n;
        }

        if (_.pos + data.len > _.buf.len) {
            try _.flushBuffer();
        }

        @memcpy(_.buf[_.pos .. _.pos + data.len], data);
        _.pos += data.len;
        return data.len;
    }

    /// Writes a metric line, appending a `\n` separator when batching multiple lines.
    pub fn writeMetricLine(*_, metric: []const u8): CadenceError!usize {
        if (metric.len == 0) return 0;
        const need_newline = _.pos > 0;
        const needed = metric.len + (if (need_newline) @as(usize, 1) else @as(usize, 0));

        if (metric.len >= _.buf.len) {
            if (_.pos > 0) {
                try _.flushBuffer();
            }
            const n = try _.inner.write(metric);
            _.total_written += n;
            return n;
        }

        if (_.pos + needed > _.buf.len) {
            try _.flushBuffer();
        }

        if (_.pos > 0) {
            _.buf[_.pos] = '\n';
            _.pos += 1;
        }
        @memcpy(_.buf[_.pos .. _.pos + metric.len], metric);
        _.pos += metric.len;
        return metric.len;
    }

    /// Flushes any buffered bytes to the underlying writer (without stripping internal newlines).
    pub fn flushBuffer(*_): CadenceError!void {
        if (_.pos == 0) return;
        const slice = _.buf[0.._.pos];
        const written = try _.inner.write(slice);
        _.total_written += written;
        _.flush_count += 1;
        _.pos = 0;
    }

    /// Flushes buffered bytes and calls `flush()` on the underlying writer.
    pub fn flush(*_): CadenceError!void {
        try _.flushBuffer();
        try _.inner.flush();
    }

    pub fn deinit(*_) {
        _.flushBuffer() catch {};
        unsafe { _.allocator.free(_.buf); }
    }
}
