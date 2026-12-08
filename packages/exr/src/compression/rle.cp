// OpenEXR RLE (Run-Length Encoding) compression and decompression.
// Ported from crates.io/exr@1.74.3 `src/compression/rle.rs`.

const std = @import("std");
import { ExrError } from "../error.cp";
import { ChannelList, IntegerBounds } from "../meta/attribute.cp";
import {
    differencesToSamples,
    samplesToDifferences,
    interleaveByteBlocks,
    separateBytesFragments,
    convertEndiannessByChannels,
} from "./optimize_bytes.cp";

const MIN_RUN_LENGTH: usize = 3;
const MAX_RUN_LENGTH: usize = 127;

/// Pack a raw byte slice into OpenEXR RLE tokens (without predictor or byte-block separation).
/// Also shared with the DWA RLE section encoder.
pub fn packRleTokens(allocator: std.mem.Allocator, data_le: []const u8): ([]u8) ! ExrError {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    out.ensureTotalCapacity(allocator, data_le.len) catch return ExrError.OutOfMemory;

    let run_start: usize = 0;
    let run_end: usize = 1;

    while (run_start < data_le.len) {
        while (run_end < data_le.len &&
            data_le[run_start] == data_le[run_end] &&
            ((run_end - run_start) as i32) - 1 < (MAX_RUN_LENGTH as i32))
        {
            run_end += 1;
        }

        if (run_end - run_start >= MIN_RUN_LENGTH) {
            const count_byte: u8 = (((run_end - run_start) as i32) - 1) as u8;
            out.append(allocator, count_byte) catch return ExrError.OutOfMemory;
            out.append(allocator, data_le[run_start]) catch return ExrError.OutOfMemory;
            run_start = run_end;
        } else {
            while (run_end < data_le.len &&
                (run_end + 1 >= data_le.len ||
                    data_le[run_end] != data_le[run_end + 1] ||
                    run_end + 2 >= data_le.len ||
                    data_le[run_end + 1] != data_le[run_end + 2]) &&
                run_end - run_start < MAX_RUN_LENGTH)
            {
                run_end += 1;
            }

            const neg_len: i8 = ((run_start as i32) - (run_end as i32)) as i8;
            out.append(allocator, @bitCast(neg_len)) catch return ExrError.OutOfMemory;
            out.appendSlice(allocator, data_le[run_start..run_end]) catch return ExrError.OutOfMemory;

            run_start = run_end;
            run_end += 1;
        }
    }

    return out.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
}

/// Unpack OpenEXR RLE tokens into a raw byte slice of length `expected_byte_size`.
/// Also shared with the DWA RLE section decoder.
pub fn unpackRleTokens(
    allocator: std.mem.Allocator,
    compressed_le: []const u8,
    expected_byte_size: usize,
    pedantic: bool,
): ([]u8) ! ExrError {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    const initial_cap = if (expected_byte_size < 16384) expected_byte_size else 16384;
    out.ensureTotalCapacity(allocator, initial_cap) catch return ExrError.OutOfMemory;

    let pos: usize = 0;
    while (pos < compressed_le.len && out.items.len != expected_byte_size) {
        const count_i8: i8 = @bitCast(compressed_le[pos]);
        pos += 1;
        const count: i32 = count_i8 as i32;

        if (count < 0) {
            // Copy `-count` literal bytes verbatim
            const lit_len: usize = (-count) as usize;
            if (pos + lit_len > compressed_le.len) return ExrError.CompressionFailed;
            if (out.items.len + lit_len > expected_byte_size) return ExrError.DecompressedSizeMismatch;
            out.appendSlice(allocator, compressed_le[pos .. pos + lit_len]) catch return ExrError.OutOfMemory;
            pos += lit_len;
        } else {
            // Repeat the next byte `count + 1` times
            if (pos >= compressed_le.len) return ExrError.CompressionFailed;
            const val = compressed_le[pos];
            pos += 1;
            const rep_len: usize = (count as usize) + 1;
            if (out.items.len + rep_len > expected_byte_size) return ExrError.DecompressedSizeMismatch;
            const old_len = out.items.len;
            out.resize(allocator, old_len + rep_len) catch return ExrError.OutOfMemory;
            @memset(out.items[old_len .. old_len + rep_len], val);
        }
    }

    if (pedantic && pos < compressed_le.len) {
        return ExrError.CompressionFailed;
    }
    if (out.items.len != expected_byte_size) {
        return ExrError.DecompressedSizeMismatch;
    }

    return out.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
}

/// Compress uncompressed native-endian pixel bytes using OpenEXR RLE.
pub fn compressBytes(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    uncompressed_ne: []const u8,
    rectangle: IntegerBounds,
): ([]u8) ! ExrError {
    if (uncompressed_ne.len == 0) {
        return allocator.alloc(u8, 0) catch return ExrError.OutOfMemory;
    }
    let work = allocator.alloc(u8, uncompressed_ne.len) catch return ExrError.OutOfMemory;
    defer allocator.free(work);
    @memcpy(work, uncompressed_ne);

    convertEndiannessByChannels(work, channels, rectangle) catch |e| return e;
    separateBytesFragments(allocator, work) catch |e| return e;
    samplesToDifferences(work);
    return packRleTokens(allocator, work);
}

/// Decompress OpenEXR RLE bytes back into native-endian pixel bytes.
pub fn decompressBytes(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    compressed_le: []const u8,
    rectangle: IntegerBounds,
    expected_byte_size: usize,
    pedantic: bool,
): ([]u8) ! ExrError {
    if (expected_byte_size == 0) {
        return allocator.alloc(u8, 0) catch return ExrError.OutOfMemory;
    }
    const decompressed = unpackRleTokens(allocator, compressed_le, expected_byte_size, pedantic) catch |e| return e;
    errdefer allocator.free(decompressed);

    differencesToSamples(decompressed);
    interleaveByteBlocks(allocator, decompressed) catch |e| return e;
    convertEndiannessByChannels(decompressed, channels, rectangle) catch |e| return e;
    return decompressed;
}
