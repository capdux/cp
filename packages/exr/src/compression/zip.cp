// OpenEXR ZIP (16-scanline) and ZIPS (1-scanline) compression reusing `cap:deflate`.
// Ported from crates.io/exr@1.74.3 `src/compression/zip.rs`.

const std = @import("std");
import { compressZlib, decompressZlib } from "cap:deflate";
import { ExrError } from "../error.cp";
import { ChannelList, IntegerBounds } from "../meta/attribute.cp";
import {
    differencesToSamples,
    samplesToDifferences,
    interleaveByteBlocks,
    separateBytesFragments,
    convertEndiannessByChannels,
} from "./optimize_bytes.cp";

/// Compress native-endian pixel bytes using OpenEXR ZIP/ZIPS (byte separation + predictor + zlib).
pub fn compressBytes(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    uncompressed_ne: []const u8,
    rectangle: IntegerBounds,
): ([]u8) ! ExrError {
    if (uncompressed_ne.len == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }
    let work = unsafe { allocator.alloc(u8, uncompressed_ne.len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(work); } }
    @memcpy(work, uncompressed_ne);

    convertEndiannessByChannels(work, channels, rectangle) catch |e| return e;
    separateBytesFragments(allocator, work) catch |e| return e;
    samplesToDifferences(work);

    return compressZlib(allocator, work) catch return ExrError.CompressionFailed;
}

/// Decompress OpenEXR ZIP/ZIPS bytes back into native-endian pixel bytes.
pub fn decompressBytes(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    compressed_le: []const u8,
    rectangle: IntegerBounds,
    expected_byte_size: usize,
    pedantic: bool,
): ([]u8) ! ExrError {
    * = pedantic;
    if (expected_byte_size == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }
    const decompressed = decompressZlib(allocator, compressed_le) catch return ExrError.CompressionFailed;
    errdefer { unsafe { allocator.free(decompressed); } }

    if (decompressed.len != expected_byte_size) {
        return ExrError.DecompressedSizeMismatch;
    }

    differencesToSamples(decompressed);
    interleaveByteBlocks(allocator, decompressed) catch |e| return e;
    convertEndiannessByChannels(decompressed, channels, rectangle) catch |e| return e;
    return decompressed;
}

/// Compress arbitrary raw bytes using standard zlib (shared by PXR24 and DWA DC/RLE sections).
pub fn compressZlibRaw(allocator: std.mem.Allocator, input: []const u8): ([]u8) ! ExrError {
    return compressZlib(allocator, input) catch return ExrError.CompressionFailed;
}

/// Decompress arbitrary zlib bytes (shared by PXR24 and DWA DC/RLE sections).
pub fn decompressZlibRaw(allocator: std.mem.Allocator, input: []const u8): ([]u8) ! ExrError {
    return decompressZlib(allocator, input) catch return ExrError.CompressionFailed;
}
