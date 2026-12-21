// Unified OpenEXR compression and decompression dispatch for all 10 compression modes.
// Ported from crates.io/exr@1.74.3 `src/compression/mod.rs`.

const std = @import("std");
import { ExrError } from "../error.cp";
import { ChannelList, Compression, IntegerBounds } from "../meta/attribute.cp";
import { Header } from "../meta/header.cp";
import { convertEndiannessByChannels, expectedBlockByteSize } from "./optimize_bytes.cp";
import { compressBytes as rleCompress, decompressBytes as rleDecompress } from "./rle.cp";
import { compressBytes as zipCompress, decompressBytes as zipDecompress } from "./zip.cp";
import { compress as pxr24Compress, decompress as pxr24Decompress } from "./pxr24.cp";
import { compress as pizCompress, decompress as pizDecompress } from "./piz/mod.cp";
import { compress as b44Compress, decompress as b44Decompress } from "./b44/mod.cp";
import { compress as dwaCompress, decompress as dwaDecompress } from "./dwa/mod.cp";

/// Compress an uncompressed native-endian image block according to `header.compression`.
/// Per OpenEXR spec, if the compressed payload is larger than or equal to the uncompressed payload,
/// the uncompressed little-endian bytes are stored verbatim (and the decoder detects this by length).
pub fn compressImageSection(
    allocator: std.mem.Allocator,
    header: Header,
    uncompressed_ne: []const u8,
    pixel_section: IntegerBounds,
): ([]u8) ! ExrError {
    if (uncompressed_ne.len == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }

    if (header.compression == .uncompressed) {
        let out = unsafe { allocator.alloc(u8, uncompressed_ne.len) } catch return ExrError.OutOfMemory;
        @memcpy(out, uncompressed_ne);
        convertEndiannessByChannels(out, header.channels, pixel_section) catch |e| {
            unsafe { allocator.free(out); }
            return e;
        };
        return out;
    }

    const compressed = switch (header.compression) {
        .uncompressed => unreachable,
        .rle => rleCompress(allocator, header.channels, uncompressed_ne, pixel_section) catch |e| return e,
        .zip1, .zip16 => zipCompress(allocator, header.channels, uncompressed_ne, pixel_section) catch |e| return e,
        .pxr24 => pxr24Compress(allocator, header.channels, uncompressed_ne, pixel_section) catch |e| return e,
        .piz => pizCompress(allocator, header.channels, uncompressed_ne, pixel_section) catch |e| return e,
        .b44 => b44Compress(allocator, header.channels, uncompressed_ne, pixel_section, false) catch |e| return e,
        .b44a => b44Compress(allocator, header.channels, uncompressed_ne, pixel_section, true) catch |e| return e,
        .dwaa, .dwab => dwaCompress(
            allocator,
            header.channels,
            uncompressed_ne,
            pixel_section,
            header.dwaCompressionLevel(),
        ) catch |e| return e,
    };

    // OpenEXR spec: if compressed data does not shrink, store uncompressed instead
    if (compressed.len >= uncompressed_ne.len) {
        unsafe { allocator.free(compressed); }
        let fallback = unsafe { allocator.alloc(u8, uncompressed_ne.len) } catch return ExrError.OutOfMemory;
        @memcpy(fallback, uncompressed_ne);
        convertEndiannessByChannels(fallback, header.channels, pixel_section) catch |e| {
            unsafe { allocator.free(fallback); }
            return e;
        };
        return fallback;
    }

    return compressed;
}

/// Decompress a chunk payload back into native-endian uncompressed pixel bytes.
/// Automatically handles the OpenEXR rule where `compressed_le.len == expected_byte_size`
/// indicates the block was stored uncompressed.
pub fn decompressImageSection(
    allocator: std.mem.Allocator,
    header: Header,
    compressed_le: []const u8,
    pixel_section: IntegerBounds,
    pedantic: bool,
): ([]u8) ! ExrError {
    const expected_byte_size = expectedBlockByteSize(header.channels, pixel_section) catch |e| return e;

    if (expected_byte_size == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }

    // OpenEXR spec: if stored byte size equals uncompressed size, it was stored uncompressed
    if (header.compression == .uncompressed || compressed_le.len == expected_byte_size) {
        if (compressed_le.len != expected_byte_size) return ExrError.DecompressedSizeMismatch;
        let out = unsafe { allocator.alloc(u8, expected_byte_size) } catch return ExrError.OutOfMemory;
        @memcpy(out, compressed_le);
        convertEndiannessByChannels(out, header.channels, pixel_section) catch |e| {
            unsafe { allocator.free(out); }
            return e;
        };
        return out;
    }

    return switch (header.compression) {
        .uncompressed => unreachable,
        .rle => rleDecompress(allocator, header.channels, compressed_le, pixel_section, expected_byte_size, pedantic),
        .zip1, .zip16 => zipDecompress(allocator, header.channels, compressed_le, pixel_section, expected_byte_size, pedantic),
        .pxr24 => pxr24Decompress(allocator, header.channels, compressed_le, pixel_section, expected_byte_size, pedantic),
        .piz => pizDecompress(allocator, header.channels, compressed_le, pixel_section, expected_byte_size, pedantic),
        .b44, .b44a => b44Decompress(allocator, header.channels, compressed_le, pixel_section, expected_byte_size, pedantic),
        .dwaa, .dwab => dwaDecompress(allocator, header.channels, compressed_le, pixel_section, expected_byte_size, pedantic),
    };
}
