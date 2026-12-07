// 1:1 port of stream-buffers/lib/readable_streambuffer.js
const std = @import("std");
import {
    DEFAULT_INITIAL_SIZE,
    DEFAULT_INCREMENT_AMOUNT,
    DEFAULT_FREQUENCY,
    DEFAULT_CHUNK_SIZE,
    Encoding,
    StreamBufferError,
    decodeString,
    calcNewCapacity,
} from "./constants.cp";

/// Configuration options for `ReadableStreamBuffer`.
pub struct ReadableStreamBufferOptions {
    pub frequency: u64 = DEFAULT_FREQUENCY,
    pub chunkSize: usize = DEFAULT_CHUNK_SIZE,
    pub initialSize: usize = DEFAULT_INITIAL_SIZE,
    pub incrementAmount: usize = DEFAULT_INCREMENT_AMOUNT,
}

/// Buffer-backed readable stream that queues written data in a dynamically growing
/// byte buffer and emits chunks of up to `chunkSize` bytes.
///
/// Mirrors `ReadableStreamBuffer` from `stream-buffers@3.0.3`.
pub struct ReadableStreamBuffer {
    allocator: std.mem.Allocator,
    buffer: []u8,
    len: usize,
    pub stopped: bool,
    pub frequency: u64,
    pub chunkSize: usize,
    pub incrementAmount: usize,
    allow_push: bool,
    eof_pushed: bool,

    /// Create a new `ReadableStreamBuffer` with the given options.
    pub static fn init(allocator: std.mem.Allocator, opts: ReadableStreamBufferOptions): !ReadableStreamBuffer {
        const init_size = if (opts.initialSize > 0) opts.initialSize else DEFAULT_INITIAL_SIZE;
        const chunk_size = if (opts.chunkSize > 0) opts.chunkSize else DEFAULT_CHUNK_SIZE;
        const inc_amount = if (opts.incrementAmount > 0) opts.incrementAmount else DEFAULT_INCREMENT_AMOUNT;
        const buf = try allocator.alloc(u8, init_size);
        return ReadableStreamBuffer{
            .allocator = allocator,
            .buffer = buf,
            .len = 0,
            .stopped = false,
            .frequency = opts.frequency,
            .chunkSize = chunk_size,
            .incrementAmount = inc_amount,
            .allow_push = false,
            .eof_pushed = false,
        };
    }

    /// Release the underlying byte buffer.
    pub fn deinit(*_) {
        _.allocator.free(_.buffer);
        _.buffer = &.{};
        _.len = 0;
    }

    /// Current number of buffered unread bytes.
    pub fn size(): usize {
        return _.len;
    }

    /// Current allocated capacity of the backing buffer in bytes.
    pub fn maxSize(): usize {
        return _.buffer.len;
    }

    /// Return whether `stop()` has been called.
    pub fn isStopped(): bool {
        return _.stopped;
    }

    /// Return whether the stream has been stopped and drained (EOF).
    pub fn isEnded(): bool {
        return _.stopped and _.len == 0;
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

    /// Append raw bytes into the readable buffer.
    /// Returns `StreamBufferError.StreamStopped` if `stop()` was already called.
    pub fn put(*_, data: []const u8): !void {
        if (_.stopped) {
            return StreamBufferError.StreamStopped;
        }
        if (data.len == 0) {
            return;
        }
        try _.increaseBufferIfNecessary(data.len);
        @memcpy(_.buffer[_.len .. _.len + data.len], data);
        _.len += data.len;
    }

    /// Decode `data` using `encoding` and append the resulting bytes into the readable buffer.
    pub fn putEncoded(*_, data: []const u8, encoding: Encoding): !void {
        if (_.stopped) {
            return StreamBufferError.StreamStopped;
        }
        const decoded = try decodeString(_.allocator, data, encoding);
        defer _.allocator.free(decoded);
        try _.put(decoded);
    }

    /// Signal that no more data will be put into this stream.
    /// Returns `StreamBufferError.AlreadyStopped` if called more than once.
    pub fn stop(*_): !void {
        if (_.stopped) {
            return StreamBufferError.AlreadyStopped;
        }
        _.stopped = true;
        if (_.len == 0) {
            _.eof_pushed = true;
        }
    }

    /// Pull the next chunk of up to `chunkSize` bytes (mirrors `sendData()` + `_read()`).
    /// Returns `null` when no bytes are currently available (or stream is stopped and empty).
    /// Caller owns the returned slice and must free it with the buffer's allocator.
    pub fn readChunk(*_): !([]u8)? {
        _.allow_push = true;
        const amount = @min(_.chunkSize, _.len);
        if (amount == 0) {
            if (_.stopped) {
                _.eof_pushed = true;
            }
            return null;
        }

        let chunk = try _.allocator.alloc(u8, amount);
        @memcpy(chunk, _.buffer[0..amount]);

        const remaining = _.len - amount;
        if (remaining > 0) {
            std.mem.copyForwards(u8, _.buffer[0..remaining], _.buffer[amount.._.len]);
        }
        _.len = remaining;

        if (_.len == 0 and _.stopped) {
            _.eof_pushed = true;
        }

        return chunk;
    }

    /// Drain all currently buffered bytes into a single newly allocated slice.
    /// Returns `null` if the buffer is empty.
    pub fn readAll(*_): !([]u8)? {
        if (_.len == 0) {
            return null;
        }
        let out = try _.allocator.alloc(u8, _.len);
        @memcpy(out, _.buffer[0.._.len]);
        _.len = 0;
        if (_.stopped) {
            _.eof_pushed = true;
        }
        return out;
    }
}
