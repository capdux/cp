// Stream I/O abstractions and error types for brotli@2.2.0.

const std = @import("std");

pub err BrotliJsError {
    UnexpectedEof,
    OutputBufferTooSmall,
    InvalidWindowBits,
    InvalidMetaBlock,
    InvalidHuffmanTable,
    InvalidCodeLengths,
    InvalidContextMap,
    InvalidDistance,
    InvalidTransform,
    TrailingGarbage,
    CompressionFailed,
    OutOfMemory,
}

/// Byte-buffer input stream matching brotli.js `BrotliInput`.
pub struct BrotliInput {
    buffer: []const u8,
    pos: usize = 0,

    pub static fn init(buffer: []const u8): BrotliInput {
        return BrotliInput{ .buffer = buffer, .pos = 0 };
    }

    pub fn remaining(): usize {
        return if (_.pos >= _.buffer.len) 0 else _.buffer.len - _.pos;
    }

    pub fn read(*_, buf: []u8, offset: usize, count: usize): usize {
        let n = count;
        if (_.pos + n > _.buffer.len) {
            n = _.buffer.len - _.pos;
        }
        if (offset + n > buf.len) {
            n = if (offset >= buf.len) 0 else buf.len - offset;
        }
        if (n > 0) {
            @memcpy(buf[offset .. offset + n], _.buffer[_.pos .. _.pos + n]);
            _.pos += n;
        }
        return n;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Fixed-capacity byte-buffer output stream matching brotli.js `BrotliOutput`.
pub struct BrotliOutput {
    buffer: []u8,
    pos: usize = 0,

    pub static fn init(buffer: []u8): BrotliOutput {
        return BrotliOutput{ .buffer = buffer, .pos = 0 };
    }

    pub fn write(*_, buf: []const u8, count: usize): usize ! BrotliJsError {
        if (_.pos + count > _.buffer.len) {
            return BrotliJsError.OutputBufferTooSmall;
        }
        if (count > 0) {
            @memcpy(_.buffer[_.pos .. _.pos + count], buf[0..count]);
            _.pos += count;
        }
        return count;
    }

    pub fn written(): []const u8 {
        return _.buffer[0.._.pos];
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Growing ArrayList-backed output sink for dynamic decompression when output size is unknown.
pub struct BrotliDynamicOutput {
    alloc: std.mem.Allocator,
    list: std.ArrayList(u8) = std.ArrayList(u8).empty,

    pub static fn init(alloc: std.mem.Allocator): BrotliDynamicOutput {
        return BrotliDynamicOutput{ .alloc = alloc };
    }

    pub fn deinit(*_) {
        _.list.deinit(_.alloc);
    }

    pub fn write(*_, data: []const u8): void ! BrotliJsError {
        _.list.appendSlice(_.alloc, data) catch return BrotliJsError.OutOfMemory;
    }

    pub fn toOwnedSlice(*_): ([]u8) ! BrotliJsError {
        return _.list.toOwnedSlice(_.alloc) catch return BrotliJsError.OutOfMemory;
    }
}
