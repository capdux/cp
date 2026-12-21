// Streaming & bounded DeflateDecoder, ZlibDecoder, and GzipDecoder wrappers.

import { inflateBytes, inflateBytesZlib, inflateBytesGzip } from "./inflate.cp";
import { GzipHeader, parseGzipHeader } from "./gzip_header.cp";

const std = @import("std");

/// Streaming raw RFC 1951 DEFLATE decoder with optional maximum output size guard.
pub struct DeflateDecoder {
    pub allocator: std.mem.Allocator,
    pub input_buf: std.ArrayListUnmanaged(u8),
    pub max_output_bytes: usize?,
    pub total_in: usize,
    pub total_out: usize,

    pub static fn init(allocator: std.mem.Allocator): DeflateDecoder {
        return DeflateDecoder {
            allocator: allocator,
            input_buf: std.ArrayListUnmanaged(u8).empty,
            max_output_bytes: null,
            total_in: 0,
            total_out: 0,
        };
    }

    pub static fn initBounded(allocator: std.mem.Allocator, max_output_bytes: usize): DeflateDecoder {
        return DeflateDecoder {
            allocator: allocator,
            input_buf: std.ArrayListUnmanaged(u8).empty,
            max_output_bytes: max_output_bytes,
            total_in: 0,
            total_out: 0,
        };
    }

    pub fn deinit(*_) {
        _.input_buf.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.input_buf.clearRetainingCapacity();
        _.total_in = 0;
        _.total_out = 0;
    }

    pub fn write(*_, chunk: []const u8): !usize {
        try _.input_buf.appendSlice(_.allocator, chunk);
        _.total_in += chunk.len;
        return chunk.len;
    }

    pub fn writeAll(*_, chunk: []const u8): !void {
        * = try _.write(chunk);
    }

    pub fn totalIn(): usize { return _.total_in; }
    pub fn totalOut(): usize { return _.total_out; }

    pub fn finish(*_): ![]u8 {
        const out = try inflateBytes(_.allocator, _.input_buf.items);
        if (lim := _.max_output_bytes) {
            if (out.len > lim) {
                unsafe { _.allocator.free(out); }
                return error.OutputLimitExceeded;
            }
        }
        _.total_out = out.len;
        return out;
    }
}

/// Streaming RFC 1950 Zlib decoder with checksum validation and optional output bound.
pub struct ZlibDecoder {
    pub allocator: std.mem.Allocator,
    pub input_buf: std.ArrayListUnmanaged(u8),
    pub max_output_bytes: usize?,
    pub total_in: usize,
    pub total_out: usize,

    pub static fn init(allocator: std.mem.Allocator): ZlibDecoder {
        return ZlibDecoder {
            allocator: allocator,
            input_buf: std.ArrayListUnmanaged(u8).empty,
            max_output_bytes: null,
            total_in: 0,
            total_out: 0,
        };
    }

    pub static fn initBounded(allocator: std.mem.Allocator, max_output_bytes: usize): ZlibDecoder {
        return ZlibDecoder {
            allocator: allocator,
            input_buf: std.ArrayListUnmanaged(u8).empty,
            max_output_bytes: max_output_bytes,
            total_in: 0,
            total_out: 0,
        };
    }

    pub fn deinit(*_) {
        _.input_buf.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.input_buf.clearRetainingCapacity();
        _.total_in = 0;
        _.total_out = 0;
    }

    pub fn write(*_, chunk: []const u8): !usize {
        try _.input_buf.appendSlice(_.allocator, chunk);
        _.total_in += chunk.len;
        return chunk.len;
    }

    pub fn writeAll(*_, chunk: []const u8): !void {
        * = try _.write(chunk);
    }

    pub fn totalIn(): usize { return _.total_in; }
    pub fn totalOut(): usize { return _.total_out; }

    pub fn finish(*_): ![]u8 {
        const out = try inflateBytesZlib(_.allocator, _.input_buf.items);
        if (lim := _.max_output_bytes) {
            if (out.len > lim) {
                unsafe { _.allocator.free(out); }
                return error.OutputLimitExceeded;
            }
        }
        _.total_out = out.len;
        return out;
    }
}

/// Streaming RFC 1952 Gzip decoder exposing the parsed `GzipHeader` and CRC-32/ISIZE validation.
pub struct GzipDecoder {
    pub allocator: std.mem.Allocator,
    pub input_buf: std.ArrayListUnmanaged(u8),
    pub max_output_bytes: usize?,
    pub total_in: usize,
    pub total_out: usize,

    pub static fn init(allocator: std.mem.Allocator): GzipDecoder {
        return GzipDecoder {
            allocator: allocator,
            input_buf: std.ArrayListUnmanaged(u8).empty,
            max_output_bytes: null,
            total_in: 0,
            total_out: 0,
        };
    }

    pub static fn initBounded(allocator: std.mem.Allocator, max_output_bytes: usize): GzipDecoder {
        return GzipDecoder {
            allocator: allocator,
            input_buf: std.ArrayListUnmanaged(u8).empty,
            max_output_bytes: max_output_bytes,
            total_in: 0,
            total_out: 0,
        };
    }

    pub fn deinit(*_) {
        _.input_buf.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.input_buf.clearRetainingCapacity();
        _.total_in = 0;
        _.total_out = 0;
    }

    pub fn write(*_, chunk: []const u8): !usize {
        try _.input_buf.appendSlice(_.allocator, chunk);
        _.total_in += chunk.len;
        return chunk.len;
    }

    pub fn writeAll(*_, chunk: []const u8): !void {
        * = try _.write(chunk);
    }

    pub fn header(): !GzipHeader {
        const parsed = try parseGzipHeader(_.input_buf.items);
        return parsed.header;
    }

    pub fn totalIn(): usize { return _.total_in; }
    pub fn totalOut(): usize { return _.total_out; }

    pub fn finish(*_): ![]u8 {
        const out = try inflateBytesGzip(_.allocator, _.input_buf.items);
        if (lim := _.max_output_bytes) {
            if (out.len > lim) {
                unsafe { _.allocator.free(out); }
                return error.OutputLimitExceeded;
            }
        }
        _.total_out = out.len;
        return out;
    }
}

/// Quick magic check for RFC 1952 Gzip streams (`0x1f 0x8b 0x08`).
pub fn isGzipStream(data: []const u8): bool {
    return data.len >= 18 and data[0] == 0x1f and data[1] == 0x8b and data[2] == 8;
}

/// Quick header check for RFC 1950 Zlib streams (`CM == 8`, `(CMF*256 + FLG) % 31 == 0`).
pub fn isZlibStream(data: []const u8): bool {
    if (data.len < 6) return false;
    if ((data[0] & 0x0f) != 8 or (data[0] >> 4) > 7) return false;
    const v: u16 = (@as(u16, data[0]) << 8) | @as(u16, data[1]);
    return (v % 31) == 0;
}

/// One-shot raw DEFLATE decompression with an explicit output-size ceiling.
pub fn inflateBytesBounded(allocator: std.mem.Allocator, compressed: []const u8, max_output_bytes: usize): ![]u8 {
    let dec_s = DeflateDecoder.initBounded(allocator, max_output_bytes);
    defer dec_s.deinit();
    try dec_s.writeAll(compressed);
    return try dec_s.finish();
}

/// One-shot Zlib decompression with an explicit output-size ceiling.
pub fn inflateBytesZlibBounded(allocator: std.mem.Allocator, compressed: []const u8, max_output_bytes: usize): ![]u8 {
    let dec_s = ZlibDecoder.initBounded(allocator, max_output_bytes);
    defer dec_s.deinit();
    try dec_s.writeAll(compressed);
    return try dec_s.finish();
}

/// One-shot Gzip decompression with an explicit output-size ceiling.
pub fn inflateBytesGzipBounded(allocator: std.mem.Allocator, compressed: []const u8, max_output_bytes: usize): ![]u8 {
    let dec_s = GzipDecoder.initBounded(allocator, max_output_bytes);
    defer dec_s.deinit();
    try dec_s.writeAll(compressed);
    return try dec_s.finish();
}
