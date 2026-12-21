// OpenEXR Deep Data (deep scanline and deep tile) block structures, sample-count tables,
// compression/decompression, and deep-to-flat alpha compositing.
// Ported from OpenEXR 2.x Deep Data specification and crates.io/exr@1.74.3 deep block types.

const std = @import("std");
import { ExrError, checkedMulUsize } from "../error.cp";
import { Vec2Usize, F16 } from "../math.cp";
import { Compression, ChannelList, SampleType } from "../meta/attribute.cp";
import { Header } from "../meta/header.cp";
import { packRleTokens, unpackRleTokens } from "../compression/rle.cp";
import { compressZlibRaw, decompressZlibRaw } from "../compression/zip.cp";
import {
    differencesToSamples,
    samplesToDifferences,
    interleaveByteBlocks,
    separateBytesFragments,
} from "../compression/optimize_bytes.cp";
import { CompressedDeepScanLineBlock, CompressedDeepTileBlock } from "./chunk.cp";
import { RgbaF32 } from "../image/recursive.cp";

/// Cumulative per-pixel sample-count table for a deep image or deep block.
/// Per OpenEXR spec, `cumulative_counts[i]` stores the total number of samples
/// in pixels `0..=i`, so pixel `i` has `count(i) = cumulative[i] - cumulative[i - 1]` samples.
pub struct DeepSampleCountTable {
    pub resolution: Vec2Usize,
    pub cumulative_counts: []u32,

    /// Build a cumulative count table from per-pixel sample counts.
    pub static fn fromPerPixelCounts(
        allocator: std.mem.Allocator,
        resolution: Vec2Usize,
        counts: []const u32,
    ): DeepSampleCountTable ! ExrError {
        const expected = checkedMulUsize(resolution.x, resolution.y) catch return ExrError.IntegerOverflow;
        if (counts.len != expected) return ExrError.InvalidDeepData;

        let cum = unsafe { allocator.alloc(u32, expected) } catch return ExrError.OutOfMemory;
        let running: u32 = 0;
        let i: usize = 0;
        while (i < expected) : (i += 1) {
            const res = @addWithOverflow(running, counts[i]);
            if (res[1] != 0) {
                unsafe { allocator.free(cum); }
                return ExrError.IntegerOverflow;
            }
            running = res[0];
            cum[i] = running;
        }
        return DeepSampleCountTable {
            resolution: resolution,
            cumulative_counts: cum,
        };
    }

    /// Decode a cumulative count table from little-endian uncompressed `u32` bytes.
    pub static fn fromLittleEndianBytes(
        allocator: std.mem.Allocator,
        resolution: Vec2Usize,
        bytes: []const u8,
    ): DeepSampleCountTable ! ExrError {
        const expected = checkedMulUsize(resolution.x, resolution.y) catch return ExrError.IntegerOverflow;
        if (bytes.len != expected * 4) return ExrError.InvalidDeepData;

        let cum = unsafe { allocator.alloc(u32, expected) } catch return ExrError.OutOfMemory;
        let prev: u32 = 0;
        let i: usize = 0;
        while (i < expected) : (i += 1) {
            const v = std.mem.readInt(u32, bytes[i * 4 .. i * 4 + 4][0..4], .little);
            if (v < prev) {
                unsafe { allocator.free(cum); }
                return ExrError.InvalidDeepData;
            }
            cum[i] = v;
            prev = v;
        }
        return DeepSampleCountTable {
            resolution: resolution,
            cumulative_counts: cum,
        };
    }

    /// Encode this cumulative count table to little-endian `u32` bytes.
    pub fn toLittleEndianBytes(allocator: std.mem.Allocator): ([]u8) ! ExrError {
        let out = unsafe { allocator.alloc(u8, _.cumulative_counts.len * 4) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < _.cumulative_counts.len) : (i += 1) {
            std.mem.writeInt(u32, out[i * 4 .. i * 4 + 4][0..4], _.cumulative_counts[i], .little);
        }
        return out;
    }

    /// Total number of deep samples across all pixels in this table.
    pub fn totalSamples(): usize {
        if (_.cumulative_counts.len == 0) return 0;
        return _.cumulative_counts[_.cumulative_counts.len - 1] as usize;
    }

    /// Number of samples at flat pixel index `pixel_idx`.
    pub fn sampleCountAt(pixel_idx: usize): usize {
        if (pixel_idx >= _.cumulative_counts.len) return 0;
        const end = _.cumulative_counts[pixel_idx] as usize;
        const start: usize = if (pixel_idx == 0) 0 else (_.cumulative_counts[pixel_idx - 1] as usize);
        return end - start;
    }

    /// Start sample index for flat pixel `pixel_idx`.
    pub fn sampleStartAt(pixel_idx: usize): usize {
        if (pixel_idx == 0 || pixel_idx >= _.cumulative_counts.len) return 0;
        return _.cumulative_counts[pixel_idx - 1] as usize;
    }

    /// Maximum sample count in any single pixel.
    pub fn maxSamplesPerPixel(): usize {
        let max_c: usize = 0;
        let i: usize = 0;
        while (i < _.cumulative_counts.len) : (i += 1) {
            const c = _.sampleCountAt(i);
            if (c > max_c) max_c = c;
        }
        return max_c;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.cumulative_counts.len > 0) unsafe { allocator.free(_.cumulative_counts); }
        _.cumulative_counts = &[];
        _.resolution = Vec2Usize.zero();
    }
}

/// Compress a raw byte buffer for a deep block payload (supports `uncompressed`, `rle`, `zip1`).
pub fn compressDeepBuffer(
    allocator: std.mem.Allocator,
    compression: Compression,
    raw_le: []const u8,
): ([]u8) ! ExrError {
    if (raw_le.len == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }
    switch (compression) {
        .uncompressed => {
            const copy = unsafe { allocator.alloc(u8, raw_le.len) } catch return ExrError.OutOfMemory;
            @memcpy(copy, raw_le);
            return copy;
        },
        .rle => {
            let work = unsafe { allocator.alloc(u8, raw_le.len) } catch return ExrError.OutOfMemory;
            defer { unsafe { allocator.free(work); } }
            @memcpy(work, raw_le);
            separateBytesFragments(allocator, work) catch |e| return e;
            samplesToDifferences(work);
            const packed_bytes = packRleTokens(allocator, work) catch |e| return e;
            if (packed_bytes.len >= raw_le.len) {
                unsafe { allocator.free(packed_bytes); }
                const copy = unsafe { allocator.alloc(u8, raw_le.len) } catch return ExrError.OutOfMemory;
                @memcpy(copy, raw_le);
                return copy;
            }
            return packed_bytes;
        },
        .zip1 => {
            let work = unsafe { allocator.alloc(u8, raw_le.len) } catch return ExrError.OutOfMemory;
            defer { unsafe { allocator.free(work); } }
            @memcpy(work, raw_le);
            separateBytesFragments(allocator, work) catch |e| return e;
            samplesToDifferences(work);
            const z = compressZlibRaw(allocator, work) catch |e| return e;
            if (z.len >= raw_le.len) {
                unsafe { allocator.free(z); }
                const copy = unsafe { allocator.alloc(u8, raw_le.len) } catch return ExrError.OutOfMemory;
                @memcpy(copy, raw_le);
                return copy;
            }
            return z;
        },
        else => return ExrError.InvalidDeepData,
    }
}

/// Decompress a deep block payload buffer back to raw little-endian bytes.
pub fn decompressDeepBuffer(
    allocator: std.mem.Allocator,
    compression: Compression,
    compressed_le: []const u8,
    expected_len: usize,
    pedantic: bool,
): ([]u8) ! ExrError {
    if (expected_len == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }
    if (compression == .uncompressed || compressed_le.len == expected_len) {
        if (compressed_le.len != expected_len) return ExrError.DecompressedSizeMismatch;
        const copy = unsafe { allocator.alloc(u8, expected_len) } catch return ExrError.OutOfMemory;
        @memcpy(copy, compressed_le);
        return copy;
    }

    const raw = switch (compression) {
        .rle => unpackRleTokens(allocator, compressed_le, expected_len, pedantic) catch |e| return e,
        .zip1 => decompressZlibRaw(allocator, compressed_le) catch |e| return e,
        else => return ExrError.InvalidDeepData,
    };
    errdefer { unsafe { allocator.free(raw); } }

    if (raw.len != expected_len) return ExrError.DecompressedSizeMismatch;
    differencesToSamples(raw);
    interleaveByteBlocks(allocator, raw) catch |e| return e;
    return raw;
}

/// Uncompressed deep scanline block containing per-pixel cumulative sample counts and raw sample bytes.
pub struct DeepScanLineBlock {
    pub y_coordinate: i32,
    pub sample_counts: DeepSampleCountTable,
    pub sample_data_le: []u8,

    /// Decompress a `CompressedDeepScanLineBlock` using `header`.
    pub static fn decompress(
        allocator: std.mem.Allocator,
        block: CompressedDeepScanLineBlock,
        header: Header,
        pedantic: bool,
    ): DeepScanLineBlock ! ExrError {
        const expected_tbl_bytes = checkedMulUsize(header.layer_size.x, 4) catch return ExrError.IntegerOverflow;
        const tbl_raw = decompressDeepBuffer(
            allocator,
            header.compression,
            block.compressed_pixel_offset_table,
            expected_tbl_bytes,
            pedantic,
        ) catch |e| return e;
        defer { unsafe { allocator.free(tbl_raw); } }

        let counts = DeepSampleCountTable.fromLittleEndianBytes(
            allocator,
            Vec2Usize.new(header.layer_size.x, 1),
            tbl_raw,
        ) catch |e| return e;
        errdefer counts.deinit(allocator);

        const expected_data = checkedMulUsize(counts.totalSamples(), header.channels.bytes_per_pixel) catch return ExrError.IntegerOverflow;
        if (pedantic && expected_data != block.decompressed_sample_data_size) {
            return ExrError.InvalidDeepData;
        }

        const sample_data = decompressDeepBuffer(
            allocator,
            header.compression,
            block.compressed_sample_data_le,
            block.decompressed_sample_data_size,
            pedantic,
        ) catch |e| return e;

        return DeepScanLineBlock {
            y_coordinate: block.y_coordinate,
            sample_counts: counts,
            sample_data_le: sample_data,
        };
    }

    /// Compress this `DeepScanLineBlock` into a wire-ready `CompressedDeepScanLineBlock`.
    pub fn compress(
        allocator: std.mem.Allocator,
        compression: Compression,
    ): CompressedDeepScanLineBlock ! ExrError {
        const tbl_raw = _.sample_counts.toLittleEndianBytes(allocator) catch |e| return e;
        defer { unsafe { allocator.free(tbl_raw); } }

        const cmp_tbl = compressDeepBuffer(allocator, compression, tbl_raw) catch |e| return e;
        errdefer { unsafe { allocator.free(cmp_tbl); } }

        const cmp_data = compressDeepBuffer(allocator, compression, _.sample_data_le) catch |e| return e;

        return CompressedDeepScanLineBlock {
            y_coordinate: _.y_coordinate,
            decompressed_sample_data_size: _.sample_data_le.len,
            compressed_pixel_offset_table: cmp_tbl,
            compressed_sample_data_le: cmp_data,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.sample_counts.deinit(allocator);
        if (_.sample_data_le.len > 0) unsafe { allocator.free(_.sample_data_le); }
        _.sample_data_le = &[];
    }
}

/// A single depth-sorted deep RGBA sample for front-to-back compositing.
pub struct DeepRgbaSample {
    pub z: f32,
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,
}

/// Flatten a list of depth-sorted (front-to-back) premultiplied deep RGBA samples into a single flat `RgbaF32` pixel
/// using standard Porter-Duff `over` compositing (`C_out += (1 - A_out) * C_i`, `A_out += (1 - A_out) * A_i`).
pub fn compositeDeepSamplesFrontToBack(samples: []const DeepRgbaSample): RgbaF32 {
    let r: f32 = 0.0;
    let g: f32 = 0.0;
    let b: f32 = 0.0;
    let a: f32 = 0.0;

    for (s of samples) {
        const transp = 1.0 - a;
        if (transp <= 0.0) break;
        r += transp * s.r;
        g += transp * s.g;
        b += transp * s.b;
        a += transp * s.a;
    }

    return RgbaF32.new(r, g, b, a);
}

/// Sort a slice of `DeepRgbaSample` in ascending `z` order (front-to-back) using insertion sort.
pub fn sortDeepSamplesByDepth(samples: []DeepRgbaSample) {
    if (samples.len <= 1) return;
    let i: usize = 1;
    while (i < samples.len) : (i += 1) {
        const key = samples[i];
        let j: usize = i;
        while (j > 0 && samples[j - 1].z > key.z) {
            samples[j] = samples[j - 1];
            j -= 1;
        }
        samples[j] = key;
    }
}
