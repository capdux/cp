// no_std IO adapters, buffered ring reader, compression metrics, and error catalog.
// Mirrors crates.io/ruzstd/src/io_nostd.rs and decoding/errors.rs formatting utilities.

const std = @import("std");
import {
    FrameHeaderError,
    BlockHeaderError,
    FseTableError,
    HuffmanTableError,
    LiteralsSectionError,
    SequencesSectionError,
    DictionaryError,
    FrameDecoderError,
    BitIoError,
    CompressionError,
} from "./errors.cp";

// ============================================================================
// no_std IO Slice & Counting Adapters (mirrors io_nostd.rs)
// ============================================================================

/// Read-only cursor over an in-memory byte slice with seek and peek support.
pub struct SliceReader {
    buf: []const u8,
    pos: usize,

    pub static fn init(buf: []const u8): SliceReader {
        return SliceReader { buf: buf, pos: 0 };
    }

    pub fn remaining(): usize {
        return if (_.buf.len > _.pos) _.buf.len - _.pos else 0;
    }

    pub fn position(): usize {
        return _.pos;
    }

    pub fn read(*_, dst: []u8): usize {
        const avail = _.remaining();
        const n = if (dst.len < avail) dst.len else avail;
        if (n > 0) {
            @memcpy(dst[0..n], _.buf[_.pos.._.pos + n]);
            _.pos += n;
        }
        return n;
    }

    pub fn readExact(*_, dst: []u8): !void {
        if (_.remaining() < dst.len) {
            return error.UnexpectedEof;
        }
        @memcpy(dst, _.buf[_.pos.._.pos + dst.len]);
        _.pos += dst.len;
    }

    pub fn peekByte(): u8? {
        if (_.pos >= _.buf.len) { return null; }
        return _.buf[_.pos];
    }

    pub fn skip(*_, n: usize): !void {
        if (_.pos + n > _.buf.len) {
            return error.UnexpectedEof;
        }
        _.pos += n;
    }

    pub fn seekTo(*_, new_pos: usize): !void {
        if (new_pos > _.buf.len) {
            return error.UnexpectedEof;
        }
        _.pos = new_pos;
    }
}

/// Fixed-capacity mutable slice writer returning `error.BufferOverflow` on overflow.
pub struct SliceWriter {
    buf: []u8,
    pos: usize,

    pub static fn init(buf: []u8): SliceWriter {
        return SliceWriter { buf: buf, pos: 0 };
    }

    pub fn remaining(): usize {
        return if (_.buf.len > _.pos) _.buf.len - _.pos else 0;
    }

    pub fn written(): []const u8 {
        return _.buf[0.._.pos];
    }

    pub fn write(*_, data: []const u8): !usize {
        if (data.len > _.remaining()) {
            return error.BufferOverflow;
        }
        @memcpy(_.buf[_.pos.._.pos + data.len], data);
        _.pos += data.len;
        return data.len;
    }

    pub fn writeByte(*_, b: u8): !void {
        if (_.pos >= _.buf.len) {
            return error.BufferOverflow;
        }
        _.buf[_.pos] = b;
        _.pos += 1;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Reader wrapper that enforces a hard byte limit on reads (prevents runaway reads).
pub struct LimitedReader {
    inner: SliceReader,
    limit: usize,
    read_so_far: usize,

    pub static fn init(buf: []const u8, limit: usize): LimitedReader {
        return LimitedReader {
            inner: SliceReader.init(buf),
            limit: limit,
            read_so_far: 0,
        };
    }

    pub fn remainingBudget(): usize {
        return if (_.limit > _.read_so_far) _.limit - _.read_so_far else 0;
    }

    pub fn read(*_, dst: []u8): usize {
        const budget = _.remainingBudget();
        const cap = if (dst.len < budget) dst.len else budget;
        if (cap == 0) { return 0; }
        const n = _.inner.read(dst[0..cap]);
        _.read_so_far += n;
        return n;
    }
}

/// Growable byte writer tracking total bytes written and peak capacity.
pub struct CountingWriter {
    buf: std.ArrayListUnmanaged(u8),
    total_written: u64,

    pub static fn init(): CountingWriter {
        return CountingWriter {
            buf: std.ArrayListUnmanaged(u8).empty,
            total_written: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn write(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        try _.buf.appendSlice(alloc, data);
        _.total_written += @as(u64, data.len);
    }

    pub fn totalBytes(): u64 {
        return _.total_written;
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }
}

// ============================================================================
// Compression Ratio & Throughput Metrics
// ============================================================================

/// Summary metrics for a Zstandard compression or decompression operation.
pub struct CompressionMetrics {
    uncompressed_bytes: u64,
    compressed_bytes: u64,
    block_count: usize,
    frame_count: usize,

    pub static fn init(uncompressed_bytes: u64, compressed_bytes: u64, block_count: usize, frame_count: usize): CompressionMetrics {
        return CompressionMetrics {
            uncompressed_bytes: uncompressed_bytes,
            compressed_bytes: compressed_bytes,
            block_count: block_count,
            frame_count: frame_count,
        };
    }

    /// Compression ratio (`uncompressed / compressed`), or 1.0 if empty.
    pub fn ratio(): f64 {
        if (_.compressed_bytes == 0) { return 1.0; }
        return @as(f64, @floatFromInt(_.uncompressed_bytes)) / @as(f64, @floatFromInt(_.compressed_bytes));
    }

    /// Space savings percentage (`(1 - compressed / uncompressed) * 100.0`).
    pub fn savingsPercent(): f64 {
        if (_.uncompressed_bytes == 0) { return 0.0; }
        const frac = @as(f64, @floatFromInt(_.compressed_bytes)) / @as(f64, @floatFromInt(_.uncompressed_bytes));
        return (1.0 - frac) * 100.0;
    }
}

// ============================================================================
// Complete Error Description Lookup Helpers
// ============================================================================

/// Format a human-readable message for any `FrameHeaderError`.
pub fn describeFrameHeaderError(e: FrameHeaderError): []const u8 { return e.message(); }
pub fn describeBlockHeaderError(e: BlockHeaderError): []const u8 { return e.message(); }
pub fn describeFseTableError(e: FseTableError): []const u8 { return e.message(); }
pub fn describeHuffmanTableError(e: HuffmanTableError): []const u8 { return e.message(); }
pub fn describeLiteralsError(e: LiteralsSectionError): []const u8 { return e.message(); }
pub fn describeSequencesError(e: SequencesSectionError): []const u8 { return e.message(); }
pub fn describeDictionaryError(e: DictionaryError): []const u8 { return e.message(); }
pub fn describeFrameDecoderError(e: FrameDecoderError): []const u8 { return e.message(); }
pub fn describeBitIoError(e: BitIoError): []const u8 { return e.message(); }
pub fn describeCompressionError(e: CompressionError): []const u8 { return e.message(); }
