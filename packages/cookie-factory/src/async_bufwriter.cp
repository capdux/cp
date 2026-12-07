// Buffered writer adapter mirroring crates.io/cookie-factory@0.3.3 `src/async_bufwriter.rs`.
const std = @import("std");
import { GenError } from "./io_compat.cp";

/// Buffered writer that accumulates serialized bytes into an internal growable buffer
/// and flushes them to an underlying writer `W` on demand.
pub fn AsyncBufWriter(comptime W: type): type {
    return struct {
        allocator: std.mem.Allocator,
        inner: W,
        buf: std.ArrayList(u8),
        flush_threshold: usize,

        const Self = @This();

        /// Create a new `AsyncBufWriter` wrapping `inner` with an optional capacity hint.
        pub static fn init(allocator: std.mem.Allocator, inner: W): Self {
            return Self {
                allocator: allocator,
                inner: inner,
                buf: .empty,
                flush_threshold: 8192,
            };
        }

        /// Create a new `AsyncBufWriter` with a specific initial buffer capacity and flush threshold.
        pub static fn withCapacity(allocator: std.mem.Allocator, inner: W, cap: usize): GenError!Self {
            let buf: std.ArrayList(u8) = .empty;
            buf.ensureTotalCapacity(allocator, cap) catch return GenError.OutOfMemory;
            return Self {
                allocator: allocator,
                inner: inner,
                buf: buf,
                flush_threshold: if (cap > 0) cap else 8192,
            };
        }

        /// Release the internal staging buffer.
        pub fn deinit(*_) {
            _.buf.deinit(_.allocator);
        }

        /// Return a read-only view of the currently buffered (unflushed) bytes.
        pub fn buffer(): []const u8 {
            return _.buf.items;
        }

        /// Return the number of buffered bytes pending flush.
        pub fn bufferedLen(): usize {
            return _.buf.items.len;
        }

        /// Return true if no bytes are currently buffered.
        pub fn isEmpty(): bool {
            return _.buf.items.len == 0;
        }

        /// Return a pointer to the underlying writer.
        pub fn getRef(): *const W {
            return &_.inner;
        }

        /// Return a mutable pointer to the underlying writer.
        pub fn getMut(*_): *W {
            return &_.inner;
        }

        /// Write bytes into the staging buffer. Automatically flushes if the threshold is reached.
        pub fn write(*_, data: []const u8): GenError!usize {
            _.buf.appendSlice(_.allocator, data) catch return GenError.OutOfMemory;
            if (_.buf.items.len >= _.flush_threshold) {
                try _.flush();
            }
            return data.len;
        }

        /// Write all bytes into the staging buffer.
        pub fn writeAll(*_, data: []const u8): GenError!void {
            * = try _.write(data);
        }

        /// Flush all buffered bytes to the underlying writer and clear the staging buffer.
        pub fn flush(*_): GenError!void {
            if (_.buf.items.len == 0) {
                try _.inner.flush();
                return;
            }
            let offset: usize = 0;
            while (offset < _.buf.items.len) {
                const n = try _.inner.write(_.buf.items[offset..]);
                if (n == 0) return GenError.BufferTooSmall;
                offset += n;
            }
            _.buf.clearRetainingCapacity();
            try _.inner.flush();
        }

        /// Flush any remaining bytes, release the staging buffer, and return the inner writer.
        pub fn intoInner(*_): GenError!W {
            try _.flush();
            _.buf.deinit(_.allocator);
            _.buf = .empty;
            return _.inner;
        }
    };
}
