// Streaming DeflateEncoder, ZlibEncoder, and GzipEncoder wrappers.
// Ported 1:1 from crates.io/deflate@1.0.0 src/writer.rs.

import { CompressionOptions, Compression } from "./compression_options.cp";
import {
    Adler32Checksum,
    Crc32Checksum,
    CompressionLevel,
    getZlibHeader,
    getGzipHeader,
} from "./checksum.cp";
import { DeflateState, Flush } from "./compress.cp";

const std = @import("std");

fn compressionLevelFromOptions(options: CompressionOptions): CompressionLevel {
    if (options.isHuffmanOnly() or options.max_hash_checks <= 8) return CompressionLevel.Fastest;
    if (options.max_hash_checks >= 1000) return CompressionLevel.Maximum;
    return CompressionLevel.Default;
}

/// Streaming raw RFC 1951 DEFLATE encoder (`deflate::write::DeflateEncoder`).
pub struct DeflateEncoder {
    pub state: DeflateState,

    pub static fn init(allocator: std.mem.Allocator, compression: Compression): !DeflateEncoder {
        return DeflateEncoder {
            state: try DeflateState.init(allocator, compression.toOptions()),
        };
    }

    pub static fn initWithOptions(allocator: std.mem.Allocator, options: CompressionOptions): !DeflateEncoder {
        return DeflateEncoder {
            state: try DeflateState.init(allocator, options),
        };
    }

    pub fn deinit(*_) {
        _.state.deinit();
    }

    pub fn reset(*_) {
        _.state.reset();
    }

    pub fn write(*_, buf: []const u8): !usize {
        try _.state.compress(buf, Flush.None);
        return buf.len;
    }

    pub fn writeAll(*_, buf: []const u8): !void {
        * = try _.write(buf);
    }

    pub fn flush(*_): !void {
        try _.state.compress(&.{}, Flush.Sync);
    }

    pub fn finish(*_): ![]u8 {
        try _.state.compress(&.{}, Flush.Finish);
        return try _.state.takeOutput();
    }
}

/// Streaming RFC 1950 Zlib encoder (`deflate::write::ZlibEncoder`).
/// Prepends the 2-byte Zlib header and appends the 4-byte big-endian Adler-32 checksum.
pub struct ZlibEncoder {
    pub state: DeflateState,
    pub checksum: Adler32Checksum,
    pub header_written: bool,
    pub level: CompressionLevel,

    pub static fn init(allocator: std.mem.Allocator, compression: Compression): !ZlibEncoder {
        return try ZlibEncoder.initWithOptions(allocator, compression.toOptions());
    }

    pub static fn initWithOptions(allocator: std.mem.Allocator, options: CompressionOptions): !ZlibEncoder {
        return ZlibEncoder {
            state: try DeflateState.init(allocator, options),
            checksum: Adler32Checksum.init(),
            header_written: false,
            level: compressionLevelFromOptions(options),
        };
    }

    pub fn deinit(*_) {
        _.state.deinit();
    }

    pub fn reset(*_) {
        _.state.reset();
        _.checksum.reset();
        _.header_written = false;
    }

    fn ensureHeader(*_): !void {
        if (!_.header_written) {
            const hdr = getZlibHeader(_.level);
            try _.state.encoder_state.writer.writeRawSlice(hdr[0..]);
            _.header_written = true;
        }
    }

    pub fn write(*_, buf: []const u8): !usize {
        try _.ensureHeader();
        _.checksum.update(buf);
        try _.state.compress(buf, Flush.None);
        return buf.len;
    }

    pub fn writeAll(*_, buf: []const u8): !void {
        * = try _.write(buf);
    }

    pub fn flush(*_): !void {
        try _.ensureHeader();
        try _.state.compress(&.{}, Flush.Sync);
    }

    pub fn finish(*_): ![]u8 {
        try _.ensureHeader();
        try _.state.compress(&.{}, Flush.Finish);
        try _.state.encoder_state.writer.writeU32Be(_.checksum.currentHash());
        return try _.state.takeOutput();
    }
}

/// Streaming RFC 1952 Gzip encoder (`deflate::write::GzEncoder`).
/// Prepends the 10-byte Gzip header and appends the 4-byte little-endian CRC-32 + 4-byte ISIZE.
pub struct GzipEncoder {
    pub state: DeflateState,
    pub checksum: Crc32Checksum,
    pub header_written: bool,
    pub level: CompressionLevel,

    pub static fn init(allocator: std.mem.Allocator, compression: Compression): !GzipEncoder {
        return try GzipEncoder.initWithOptions(allocator, compression.toOptions());
    }

    pub static fn initWithOptions(allocator: std.mem.Allocator, options: CompressionOptions): !GzipEncoder {
        return GzipEncoder {
            state: try DeflateState.init(allocator, options),
            checksum: Crc32Checksum.init(),
            header_written: false,
            level: compressionLevelFromOptions(options),
        };
    }

    pub fn deinit(*_) {
        _.state.deinit();
    }

    pub fn reset(*_) {
        _.state.reset();
        _.checksum.reset();
        _.header_written = false;
    }

    fn ensureHeader(*_): !void {
        if (!_.header_written) {
            const hdr = getGzipHeader(_.level);
            try _.state.encoder_state.writer.writeRawSlice(hdr[0..]);
            _.header_written = true;
        }
    }

    pub fn write(*_, buf: []const u8): !usize {
        try _.ensureHeader();
        _.checksum.update(buf);
        try _.state.compress(buf, Flush.None);
        return buf.len;
    }

    pub fn writeAll(*_, buf: []const u8): !void {
        * = try _.write(buf);
    }

    pub fn flush(*_): !void {
        try _.ensureHeader();
        try _.state.compress(&.{}, Flush.Sync);
    }

    pub fn finish(*_): ![]u8 {
        try _.ensureHeader();
        try _.state.compress(&.{}, Flush.Finish);
        try _.state.encoder_state.writer.writeU32Le(_.checksum.currentHash());
        try _.state.encoder_state.writer.writeU32Le(_.checksum.isizeMod32());
        return try _.state.takeOutput();
    }
}
