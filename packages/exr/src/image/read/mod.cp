// High-level OpenEXR image readers: flat layers, RGBA/RGB layers, multi-part, and file helpers.
// Ported from crates.io/exr@1.74.3 `src/image/read/`.

const std = @import("std");
import { ExrError, checkedMulUsize } from "../../error.cp";
import { Vec2Usize, F16 } from "../../math.cp";
import { readFileBytes } from "../../io.cp";
import { SampleType } from "../../meta/attribute.cp";
import { Header } from "../../meta/header.cp";
import { MetaData } from "../../meta/mod.cp";
import { UncompressedBlock } from "../../block/mod.cp";
import { BlockReader, ProgressCallback } from "../../block/reader.cp";
import { RgbF32, RgbaF32 } from "../recursive.cp";
import { PixelVecRgbaF32, PixelVecRgbF32 } from "../pixel_vec.cp";
import {
    Encoding,
    Blocks,
    FlatSamples,
    AnyChannel,
    AnyChannels,
    Layer,
    FlatImage,
    RgbaImage,
    RgbImage,
} from "../mod.cp";

/// Configuration options for high-level OpenEXR image reading.
pub struct ReadConfig {
    /// When `true`, enforce strict OpenEXR spec validation on headers, offsets, and payloads.
    pub pedantic: bool,
    /// Optional progress callback receiving values in `0.0..=1.0`.
    pub on_progress: ProgressCallback?,

    pub static fn default(): ReadConfig {
        return ReadConfig {
            pedantic: false,
            on_progress: null,
        };
    }

    pub static fn strict(): ReadConfig {
        return ReadConfig {
            pedantic: true,
            on_progress: null,
        };
    }
}

/// Read only the `MetaData` (headers and attributes) from an in-memory EXR byte slice.
pub fn readMetaDataFromSlice(
    allocator: std.mem.Allocator,
    data: []const u8,
    pedantic: bool,
): MetaData ! ExrError {
    return MetaData.readFromSlice(allocator, data, pedantic);
}

/// Read only the `MetaData` from an EXR file on disk.
pub fn readMetaDataFromFile(
    allocator: std.mem.Allocator,
    path: []const u8,
    pedantic: bool,
): MetaData ! ExrError {
    const bytes = readFileBytes(allocator, path) catch |e| return e;
    defer { unsafe { allocator.free(bytes); } }
    return MetaData.readFromSlice(allocator, bytes, pedantic);
}

/// Decode a single layer (`layer_index`) from a `BlockReader` into a `Layer`.
fn decodeLayerFromReader(
    allocator: std.mem.Allocator,
    br: *BlockReader,
    layer_index: usize,
): Layer ! ExrError {
    if (layer_index >= br.meta_data.headers.len) return ExrError.InvalidChunk;
    const header = br.meta_data.headers[layer_index];
    if (header.deep) return ExrError.NotSupported;

    const ch_count = header.channels.list.len;
    let channels = unsafe { allocator.alloc(AnyChannel, ch_count) } catch return ExrError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) : (j += 1) channels[j].deinit(allocator);
        unsafe { allocator.free(channels); }
    }

    while (built < ch_count) : (built += 1) {
        const ch_desc = header.channels.list[built];
        const sub_size = ch_desc.subsampledSize(header.layer_size);
        const sample_count = checkedMulUsize(sub_size.x, sub_size.y) catch return ExrError.IntegerOverflow;
        let samples = FlatSamples.allocZero(allocator, ch_desc.sample_type, sample_count) catch |e| return e;
        errdefer samples.deinit(allocator);

        const ch_name = ch_desc.name.clone(allocator) catch |e| return e;
        channels[built] = AnyChannel {
            name: ch_name,
            sample_data: samples,
            quantize_linearly: ch_desc.quantize_linearly,
            sampling: ch_desc.sampling,
        };
    }

    const blocks = br.readAllBlocksForLayer(layer_index) catch |e| return e;
    defer {
        let bi: usize = 0;
        while (bi < blocks.len) : (bi += 1) {
            let b = blocks[bi];
            b.deinit(allocator);
        }
        unsafe { allocator.free(blocks); }
    }

    for (blk of blocks) {
        // Only populate base resolution level (0, 0) for flat layer images
        if (blk.index.level.x != 0 || blk.index.level.y != 0) continue;

        const lines = blk.enumerateLines(allocator, header) catch |e| return e;
        defer { unsafe { allocator.free(lines); } }

        for (lr of lines) {
            const ch_idx = lr.location.channel;
            if (ch_idx >= channels.len) continue;
            const ch_desc = header.channels.list[ch_idx];
            const sub_size = ch_desc.subsampledSize(header.layer_size);
            const sub_y = lr.location.position.y / ch_desc.sampling.y;
            const sub_x = lr.location.position.x / ch_desc.sampling.x;
            if (sub_y >= sub_size.y) continue;

            const start_idx = sub_y * sub_size.x + sub_x;
            const end_idx = start_idx + lr.location.sample_count;
            const line_ref = blk.lineRef(lr);

            switch (channels[ch_idx].sample_data) {
                .f16_samples => |buf| {
                    if (end_idx > buf.len) return ExrError.InvalidChunk;
                    line_ref.readIntoF16(buf[start_idx..end_idx]) catch |e| return e;
                },
                .f32_samples => |buf| {
                    if (end_idx > buf.len) return ExrError.InvalidChunk;
                    line_ref.readIntoF32(buf[start_idx..end_idx]) catch |e| return e;
                },
                .u32_samples => |buf| {
                    if (end_idx > buf.len) return ExrError.InvalidChunk;
                    line_ref.readIntoU32(buf[start_idx..end_idx]) catch |e| return e;
                },
            }
        }
    }

    const layer_attrs = header.own_attributes.clone(allocator) catch |e| return e;
    const enc = Encoding {
        compression: header.compression,
        blocks: Blocks.fromBlockDescription(header.blocks),
        line_order: header.line_order,
    };

    return Layer.new(
        header.layer_size,
        layer_attrs,
        enc,
        AnyChannels.fromOwned(channels),
    );
}

/// Read all flat layers from an in-memory OpenEXR byte slice.
pub fn readAllFlatLayersFromSlice(
    allocator: std.mem.Allocator,
    data: []const u8,
    config: ReadConfig,
): FlatImage ! ExrError {
    let br = BlockReader.fromSlice(allocator, data, config.pedantic) catch |e| return e;
    defer br.deinit();

    const layer_count = br.meta_data.headers.len;
    if (layer_count == 0) return ExrError.InvalidHeader;

    let layers = unsafe { allocator.alloc(Layer, layer_count) } catch return ExrError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) : (j += 1) layers[j].deinit(allocator);
        unsafe { allocator.free(layers); }
    }

    while (built < layer_count) : (built += 1) {
        layers[built] = decodeLayerFromReader(allocator, &br, built) catch |e| return e;
        if (cb := config.on_progress) {
            cb(((built + 1) as f64) / (layer_count as f64)) catch |e| return e;
        }
    }

    const shared = br.meta_data.headers[0].shared_attributes.clone(allocator) catch |e| return e;
    return FlatImage.fromLayers(shared, layers);
}

/// Read only the first flat layer from an in-memory OpenEXR byte slice.
pub fn readFirstFlatLayerFromSlice(
    allocator: std.mem.Allocator,
    data: []const u8,
    config: ReadConfig,
): FlatImage ! ExrError {
    let br = BlockReader.fromSlice(allocator, data, config.pedantic) catch |e| return e;
    defer br.deinit();

    if (br.meta_data.headers.len == 0) return ExrError.InvalidHeader;

    let layer = decodeLayerFromReader(allocator, &br, 0) catch |e| return e;
    errdefer layer.deinit(allocator);

    let shared = br.meta_data.headers[0].shared_attributes.clone(allocator) catch |e| return e;
    errdefer shared.deinit(allocator);

    return FlatImage.fromSingleLayer(allocator, shared, layer);
}

/// Convert a flat `Layer` into a `PixelVecRgbaF32` by resolving `R`, `G`, `B`, `A` (or `Y`) channels.
/// Missing `A` defaults to `1.0`; if only `Y` (luminance) exists, broadcasts `(Y, Y, Y, A)`.
pub fn layerToRgbaF32(
    allocator: std.mem.Allocator,
    layer: Layer,
    default_alpha: f32,
): PixelVecRgbaF32 ! ExrError {
    const r_idx = layer.channel_data.findIndexCaseInsensitive("R");
    const g_idx = layer.channel_data.findIndexCaseInsensitive("G");
    const b_idx = layer.channel_data.findIndexCaseInsensitive("B");
    const a_idx = layer.channel_data.findIndexCaseInsensitive("A");
    const y_idx = layer.channel_data.findIndexCaseInsensitive("Y");

    let grid = PixelVecRgbaF32.init(allocator, layer.size, RgbaF32.new(0.0, 0.0, 0.0, default_alpha)) catch |e| return e;
    const count = grid.pixels.len;

    let i: usize = 0;
    while (i < count) : (i += 1) {
        let r: f32 = 0.0;
        let g: f32 = 0.0;
        let b: f32 = 0.0;
        let a: f32 = default_alpha;

        if (ri := r_idx) r = layer.channel_data.list[ri].sample_data.getF32(i);
        if (gi := g_idx) g = layer.channel_data.list[gi].sample_data.getF32(i);
        if (bi := b_idx) b = layer.channel_data.list[bi].sample_data.getF32(i);
        if (ai := a_idx) a = layer.channel_data.list[ai].sample_data.getF32(i);

        if (r_idx == null && g_idx == null && b_idx == null) {
            if (yi := y_idx) {
                const lum = layer.channel_data.list[yi].sample_data.getF32(i);
                r = lum;
                g = lum;
                b = lum;
            }
        }

        grid.pixels[i] = RgbaF32.new(r, g, b, a);
    }

    return grid;
}

/// Convert a flat `Layer` into a `PixelVecRgbF32` by resolving `R`, `G`, `B` (or `Y`) channels.
pub fn layerToRgbF32(
    allocator: std.mem.Allocator,
    layer: Layer,
): PixelVecRgbF32 ! ExrError {
    const r_idx = layer.channel_data.findIndexCaseInsensitive("R");
    const g_idx = layer.channel_data.findIndexCaseInsensitive("G");
    const b_idx = layer.channel_data.findIndexCaseInsensitive("B");
    const y_idx = layer.channel_data.findIndexCaseInsensitive("Y");

    let grid = PixelVecRgbF32.init(allocator, layer.size, RgbF32.zero()) catch |e| return e;
    const count = grid.pixels.len;

    let i: usize = 0;
    while (i < count) : (i += 1) {
        let r: f32 = 0.0;
        let g: f32 = 0.0;
        let b: f32 = 0.0;

        if (ri := r_idx) r = layer.channel_data.list[ri].sample_data.getF32(i);
        if (gi := g_idx) g = layer.channel_data.list[gi].sample_data.getF32(i);
        if (bi := b_idx) b = layer.channel_data.list[bi].sample_data.getF32(i);

        if (r_idx == null && g_idx == null && b_idx == null) {
            if (yi := y_idx) {
                const lum = layer.channel_data.list[yi].sample_data.getF32(i);
                r = lum;
                g = lum;
                b = lum;
            }
        }

        grid.pixels[i] = RgbF32.new(r, g, b);
    }

    return grid;
}

/// Read the first layer of an EXR byte slice as an `RgbaImage` (`f32` RGBA pixels).
pub fn readFirstRgbaLayerFromSlice(
    allocator: std.mem.Allocator,
    data: []const u8,
    config: ReadConfig,
): RgbaImage ! ExrError {
    let flat = readFirstFlatLayerFromSlice(allocator, data, config) catch |e| return e;
    defer flat.deinit(allocator);

    let grid = layerToRgbaF32(allocator, flat.layers[0], 1.0) catch |e| return e;
    errdefer grid.deinit(allocator);

    let img_attrs = flat.attributes.clone(allocator) catch |e| return e;
    errdefer img_attrs.deinit(allocator);

    let layer_attrs = flat.layers[0].attributes.clone(allocator) catch |e| return e;
    return RgbaImage {
        attributes: img_attrs,
        layer_attributes: layer_attrs,
        encoding: flat.layers[0].encoding,
        pixels: grid,
    };
}

/// Read the first layer of an EXR byte slice as an `RgbImage` (`f32` RGB pixels).
pub fn readFirstRgbLayerFromSlice(
    allocator: std.mem.Allocator,
    data: []const u8,
    config: ReadConfig,
): RgbImage ! ExrError {
    let flat = readFirstFlatLayerFromSlice(allocator, data, config) catch |e| return e;
    defer flat.deinit(allocator);

    let grid = layerToRgbF32(allocator, flat.layers[0]) catch |e| return e;
    errdefer grid.deinit(allocator);

    let img_attrs = flat.attributes.clone(allocator) catch |e| return e;
    errdefer img_attrs.deinit(allocator);

    let layer_attrs = flat.layers[0].attributes.clone(allocator) catch |e| return e;
    return RgbImage {
        attributes: img_attrs,
        layer_attributes: layer_attrs,
        encoding: flat.layers[0].encoding,
        pixels: grid,
    };
}

/// Read all flat layers from an OpenEXR file on disk.
pub fn readAllFlatLayersFromFile(
    allocator: std.mem.Allocator,
    path: []const u8,
): FlatImage ! ExrError {
    const bytes = readFileBytes(allocator, path) catch |e| return e;
    defer { unsafe { allocator.free(bytes); } }
    return readAllFlatLayersFromSlice(allocator, bytes, ReadConfig.default());
}

/// Read the first flat layer from an OpenEXR file on disk.
pub fn readFirstFlatLayerFromFile(
    allocator: std.mem.Allocator,
    path: []const u8,
): FlatImage ! ExrError {
    const bytes = readFileBytes(allocator, path) catch |e| return e;
    defer { unsafe { allocator.free(bytes); } }
    return readFirstFlatLayerFromSlice(allocator, bytes, ReadConfig.default());
}

/// Read the first RGBA layer from an OpenEXR file on disk.
pub fn readFirstRgbaLayerFromFile(
    allocator: std.mem.Allocator,
    path: []const u8,
): RgbaImage ! ExrError {
    const bytes = readFileBytes(allocator, path) catch |e| return e;
    defer { unsafe { allocator.free(bytes); } }
    return readFirstRgbaLayerFromSlice(allocator, bytes, ReadConfig.default());
}
