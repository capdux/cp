// High-level OpenEXR image writers: flat multi-layer images, RGBA/RGB F32/F16 helpers, and file I/O.
// Ported from crates.io/exr@1.74.3 `src/image/write/`.

const std = @import("std");
import { ExrError } from "../../error.cp";
import { Vec2Usize, F16 } from "../../math.cp";
import { writeFileBytes } from "../../io.cp";
import { Compression, SampleType, Text } from "../../meta/attribute.cp";
import { ImageAttributes, LayerAttributes } from "../../meta/header.cp";
import { MetaData } from "../../meta/mod.cp";
import { BlockIndex, UncompressedBlock } from "../../block/mod.cp";
import { BlockWriter } from "../../block/writer.cp";
import { expectedBlockByteSize } from "../../compression/optimize_bytes.cp";
import { RgbF32, RgbaF32, RgbF16, RgbaF16 } from "../recursive.cp";
import {
    Encoding,
    FlatSamples,
    AnyChannel,
    AnyChannels,
    Layer,
    FlatImage,
    RgbaImage,
    RgbImage,
} from "../mod.cp";

/// Encode a `FlatImage` (single or multi-layer, scanline or tiled) into an owned OpenEXR byte buffer.
pub fn writeFlatImageToBuffer(
    allocator: std.mem.Allocator,
    image: FlatImage,
    strict: bool,
): ([]u8) ! ExrError {
    let meta = image.toMetaData(allocator) catch |e| return e;
    defer meta.deinit(allocator);

    let bw = BlockWriter.init(allocator, meta, strict) catch |e| return e;
    defer bw.deinit();

    const geoms = meta.enumerateBlockGeometries(allocator) catch |e| return e;
    defer { unsafe { allocator.free(geoms); } }

    for (g of geoms) {
        const layer = image.layers[g.layer_index];
        const header = meta.headers[g.layer_index];

        const idx = BlockIndex {
            layer: g.layer_index,
            level: g.level,
            pixel_position: g.pixel_position,
            pixel_size: g.pixel_size,
        };

        const bounds = idx.toAbsoluteBounds(header.own_attributes.layer_position);
        const byte_len = expectedBlockByteSize(header.channels, bounds) catch |e| return e;

        let buf = unsafe { allocator.alloc(u8, byte_len) } catch return ExrError.OutOfMemory;
        @memset(buf, 0);

        let block = UncompressedBlock {
            index: idx,
            data: buf,
        };
        defer block.deinit(allocator);

        const lines = block.enumerateLines(allocator, header) catch |e| return e;
        defer { unsafe { allocator.free(lines); } }

        for (lr of lines) {
            const ch_idx = lr.location.channel;
            const ch = layer.channel_data.list[ch_idx];
            const sub_size = header.channels.list[ch_idx].subsampledSize(layer.size);
            const sub_y = lr.location.position.y / ch.sampling.y;
            const sub_x = lr.location.position.x / ch.sampling.x;
            const start_idx = sub_y * sub_size.x + sub_x;
            const end_idx = start_idx + lr.location.sample_count;

            let line_mut = block.lineRefMut(lr);
            switch (ch.sample_data) {
                .f16_samples => |s| {
                    if (end_idx > s.len) return ExrError.InvalidBounds;
                    line_mut.writeFromF16(s[start_idx..end_idx]) catch |e| return e;
                },
                .f32_samples => |s| {
                    if (end_idx > s.len) return ExrError.InvalidBounds;
                    line_mut.writeFromF32(s[start_idx..end_idx]) catch |e| return e;
                },
                .u32_samples => |s| {
                    if (end_idx > s.len) return ExrError.InvalidBounds;
                    line_mut.writeFromU32(s[start_idx..end_idx]) catch |e| return e;
                },
            }
        }

        bw.writeBlock(block) catch |e| return e;
    }

    return bw.finish();
}

/// Encode an `RgbaF32` pixel slice into an OpenEXR byte buffer with the specified `encoding`
/// and target `sample_type` (`SampleType.f16` or `SampleType.f32`).
pub fn writeRgbaF32ToBuffer(
    allocator: std.mem.Allocator,
    resolution: Vec2Usize,
    pixels: []const RgbaF32,
    encoding: Encoding,
    sample_type: SampleType,
): ([]u8) ! ExrError {
    const count = resolution.area();
    if (pixels.len != count) return ExrError.InvalidBounds;

    let ch_slice = unsafe { allocator.alloc(AnyChannel, 4) } catch return ExrError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) : (j += 1) ch_slice[j].deinit(allocator);
        unsafe { allocator.free(ch_slice); }
    }

    const names: [4][]const u8 = ["A", "B", "G", "R"];
    let ci: usize = 0;
    while (ci < 4) : (ci += 1) {
        let samples = FlatSamples.allocZero(allocator, sample_type, count) catch |e| return e;
        errdefer samples.deinit(allocator);

        let i: usize = 0;
        while (i < count) : (i += 1) {
            const v: f32 = switch (ci) {
                0 => pixels[i].a,
                1 => pixels[i].b,
                2 => pixels[i].g,
                else => pixels[i].r,
            };
            switch (samples) {
                .f16_samples => |buf| buf[i] = F16.fromF32(v),
                .f32_samples => |buf| buf[i] = v,
                .u32_samples => |buf| buf[i] = if (v > 0.0) (v as u32) else 0,
            }
        }

        const is_alpha = (ci == 0);
        ch_slice[ci] = AnyChannel.new(allocator, names[ci], samples, is_alpha) catch |e| return e;
        built += 1;
    }

    let layer = Layer.new(
        resolution,
        LayerAttributes.init(),
        encoding,
        AnyChannels.fromOwned(ch_slice),
    );
    let img = FlatImage.fromSingleLayer(allocator, ImageAttributes.withSize(resolution), layer) catch |e| {
        layer.deinit(allocator);
        return e;
    };
    defer img.deinit(allocator);

    return writeFlatImageToBuffer(allocator, img, true);
}

/// Encode an `RgbF32` pixel slice into an OpenEXR byte buffer with the specified `encoding`
/// and target `sample_type`.
pub fn writeRgbF32ToBuffer(
    allocator: std.mem.Allocator,
    resolution: Vec2Usize,
    pixels: []const RgbF32,
    encoding: Encoding,
    sample_type: SampleType,
): ([]u8) ! ExrError {
    const count = resolution.area();
    if (pixels.len != count) return ExrError.InvalidBounds;

    let ch_slice = unsafe { allocator.alloc(AnyChannel, 3) } catch return ExrError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) : (j += 1) ch_slice[j].deinit(allocator);
        unsafe { allocator.free(ch_slice); }
    }

    const names: [3][]const u8 = ["B", "G", "R"];
    let ci: usize = 0;
    while (ci < 3) : (ci += 1) {
        let samples = FlatSamples.allocZero(allocator, sample_type, count) catch |e| return e;
        errdefer samples.deinit(allocator);

        let i: usize = 0;
        while (i < count) : (i += 1) {
            const v: f32 = switch (ci) {
                0 => pixels[i].b,
                1 => pixels[i].g,
                else => pixels[i].r,
            };
            switch (samples) {
                .f16_samples => |buf| buf[i] = F16.fromF32(v),
                .f32_samples => |buf| buf[i] = v,
                .u32_samples => |buf| buf[i] = if (v > 0.0) (v as u32) else 0,
            }
        }

        ch_slice[ci] = AnyChannel.new(allocator, names[ci], samples, false) catch |e| return e;
        built += 1;
    }

    let layer = Layer.new(
        resolution,
        LayerAttributes.init(),
        encoding,
        AnyChannels.fromOwned(ch_slice),
    );
    let img = FlatImage.fromSingleLayer(allocator, ImageAttributes.withSize(resolution), layer) catch |e| {
        layer.deinit(allocator);
        return e;
    };
    defer img.deinit(allocator);

    return writeFlatImageToBuffer(allocator, img, true);
}

/// Encode an `RgbaImage` directly to an OpenEXR byte buffer.
pub fn writeRgbaImageToBuffer(
    allocator: std.mem.Allocator,
    image: RgbaImage,
    sample_type: SampleType,
): ([]u8) ! ExrError {
    return writeRgbaF32ToBuffer(allocator, image.pixels.resolution, image.pixels.pixels, image.encoding, sample_type);
}

/// Encode an `RgbImage` directly to an OpenEXR byte buffer.
pub fn writeRgbImageToBuffer(
    allocator: std.mem.Allocator,
    image: RgbImage,
    sample_type: SampleType,
): ([]u8) ! ExrError {
    return writeRgbF32ToBuffer(allocator, image.pixels.resolution, image.pixels.pixels, image.encoding, sample_type);
}

/// Write a `FlatImage` directly to a file on disk.
pub fn writeFlatImageToFile(
    allocator: std.mem.Allocator,
    path: []const u8,
    image: FlatImage,
): void ! ExrError {
    const bytes = writeFlatImageToBuffer(allocator, image, true) catch |e| return e;
    defer { unsafe { allocator.free(bytes); } }
    return writeFileBytes(path, bytes);
}

/// Write an `RgbaF32` image to a file on disk using default ZIP16 lossless encoding.
pub fn writeRgbaFile(
    allocator: std.mem.Allocator,
    path: []const u8,
    resolution: Vec2Usize,
    pixels: []const RgbaF32,
): void ! ExrError {
    const bytes = writeRgbaF32ToBuffer(allocator, resolution, pixels, Encoding.SMALL_FAST_LOSSLESS, .f32) catch |e| return e;
    defer { unsafe { allocator.free(bytes); } }
    return writeFileBytes(path, bytes);
}

/// Write an `RgbF32` image to a file on disk using default ZIP16 lossless encoding.
pub fn writeRgbFile(
    allocator: std.mem.Allocator,
    path: []const u8,
    resolution: Vec2Usize,
    pixels: []const RgbF32,
): void ! ExrError {
    const bytes = writeRgbF32ToBuffer(allocator, resolution, pixels, Encoding.SMALL_FAST_LOSSLESS, .f32) catch |e| return e;
    defer { unsafe { allocator.free(bytes); } }
    return writeFileBytes(path, bytes);
}
