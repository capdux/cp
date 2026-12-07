// 1:1 port of stream-buffers/lib/writable_streambuffer.js
const std = @import("std");
import {
    DEFAULT_INITIAL_SIZE,
    DEFAULT_INCREMENT_AMOUNT,
    Encoding,
    decodeString,
    encodeBytes,
    calcNewCapacity,
} from "./constants.cp";

/// Configuration options for `WritableStreamBuffer`.
pub struct WritableStreamBufferOptions {
    pub initialSize: usize = DEFAULT_INITIAL_SIZE,
    pub incrementAmount: usize = DEFAULT_INCREMENT_AMOUNT,
}

/// Buffer-backed writable stream that accumulates written chunks into a dynamically
/// growing byte buffer and allows draining contents as raw bytes or encoded strings.
///
/// Mirrors `WritableStreamBuffer` from `stream-buffers@3.0.3`.
pub struct WritableStreamBuffer {
    allocator: std.mem.Allocator,
    buffer: []u8,
    len: usize,
    pub incrementAmount: usize,

    /// Create a new `WritableStreamBuffer` with the given options.
    pub static fn init(allocator: std.mem.Allocator, opts: WritableStreamBufferOptions): !WritableStreamBuffer {
        const init_size = if (opts.initialSize > 0) opts.initialSize else DEFAULT_INITIAL_SIZE;
        const inc_amount = if (opts.incrementAmount > 0) opts.incrementAmount else DEFAULT_INCREMENT_AMOUNT;
        const buf = try allocator.alloc(u8, init_size);
        return WritableStreamBuffer{
            .allocator = allocator,
            .buffer = buf,
            .len = 0,
            .incrementAmount = inc_amount,
        };
    }

    /// Release the underlying byte buffer.
    pub fn deinit(*_) {
        _.allocator.free(_.buffer);
        _.buffer = &.{};
        _.len = 0;
    }

    /// Current number of written bytes stored in the buffer.
    pub fn size(): usize {
        return _.len;
    }

    /// Current allocated capacity of the backing buffer in bytes.
    pub fn maxSize(): usize {
        return _.buffer.len;
    }

    fn increaseBufferIfNecessary(*_, incoming_data_size: usize): !void {
        const new_cap = calcNewCapacity(_.buffer.len, _.len, incoming_data_size, _.incrementAmount);
        if (new_cap > _.buffer.len) {
            let new_buf = try _.allocator.alloc(u8, new_cap);
            if (_.len > 0) {
                @memcpy(new_buf[0.._.len], _.buffer[0.._.len]);
            }
            _.allocator.free(_.buffer);
            _.buffer = new_buf;
        }
    }

    /// Write raw bytes into the buffer (mirrors `_write(chunk, encoding, callback)`).
    pub fn write(*_, chunk: []const u8): !void {
        if (chunk.len == 0) {
            return;
        }
        try _.increaseBufferIfNecessary(chunk.len);
        @memcpy(_.buffer[_.len .. _.len + chunk.len], chunk);
        _.len += chunk.len;
    }

    /// Decode `data` using `encoding` and write the resulting bytes into the buffer.
    pub fn writeEncoded(*_, data: []const u8, encoding: Encoding): !void {
        const decoded = try decodeString(_.allocator, data, encoding);
        defer _.allocator.free(decoded);
        try _.write(decoded);
    }

    /// Extract up to `length` bytes (or all bytes when `length == null`) from the front of the buffer.
    /// Returns `null` when the buffer is empty (mirrors JS returning `false`).
    /// Caller owns the returned slice and must free it with the buffer's allocator.
    pub fn getContents(*_, length: usize?): !([]u8)? {
        if (_.len == 0) {
            return null;
        }
        let req: usize = _.len;
        if (l := length) {
            if (l > 0) {
                req = l;
            }
        }
        const take = @min(req, _.len);

        let data = try _.allocator.alloc(u8, take);
        @memcpy(data, _.buffer[0..take]);

        if (take < _.len) {
            const remaining = _.len - take;
            std.mem.copyForwards(u8, _.buffer[0..remaining], _.buffer[take.._.len]);
        }
        _.len -= take;
        return data;
    }

    /// Extract up to `length` bytes (or all bytes when `length == null`) from the front of the buffer
    /// and encode them as a string using `encoding`.
    /// Returns `null` when the buffer is empty (mirrors JS returning `false`).
    /// Caller owns the returned slice and must free it with the buffer's allocator.
    pub fn getContentsAsString(*_, encoding: Encoding, length: usize?): !([]u8)? {
        if (_.len == 0) {
            return null;
        }
        let req: usize = _.len;
        if (l := length) {
            if (l > 0) {
                req = l;
            }
        }
        const take = @min(req, _.len);

        const encoded = try encodeBytes(_.allocator, _.buffer[0..take], encoding);

        if (take < _.len) {
            const remaining = _.len - take;
            std.mem.copyForwards(u8, _.buffer[0..remaining], _.buffer[take.._.len]);
        }
        _.len -= take;
        return encoded;
    }
}
