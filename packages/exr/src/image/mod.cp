// High-level OpenEXR Image, Layer, AnyChannels, FlatSamples, Encoding, and RGBA/RGB image models.
// Ported from crates.io/exr@1.74.3 `src/image/mod.rs`.

const std = @import("std");
import { ExrError, checkedMulUsize } from "../error.cp";
import { Vec2Usize, Vec2I32, F16, RoundingMode } from "../math.cp";
import {
    Text,
    IntegerBounds,
    Compression,
    LineOrder,
    LevelMode,
    TileDescription,
    SampleType,
    ChannelDescription,
    ChannelList,
} from "../meta/attribute.cp";
import { Header, ImageAttributes, LayerAttributes, BlockDescription } from "../meta/header.cp";
import { MetaData } from "../meta/mod.cp";
import { Sample } from "../block/samples.cp";
import { RgbF32, RgbaF32 } from "./recursive.cp";
import { PixelVecRgbaF32, PixelVecRgbF32 } from "./pixel_vec.cp";

/// Block layout configuration for high-level `Encoding`.
pub union(enum) Blocks {
    scan_lines: void,
    tiles: Vec2Usize,

    pub fn toBlockDescription(): BlockDescription {
        return switch (_) {
            .scan_lines => BlockDescription { scan_lines: {} },
            .tiles => |sz| BlockDescription {
                tiles: TileDescription.new(sz, .singular, .down),
            },
        };
    }

    pub static fn fromBlockDescription(bd: BlockDescription): Blocks {
        return switch (bd) {
            .scan_lines => Blocks { scan_lines: {} },
            .tiles => |td| Blocks { tiles: td.tile_size },
        };
    }
}

/// High-level encoding settings controlling compression, block layout, and line order.
pub struct Encoding {
    pub compression: Compression,
    pub blocks: Blocks,
    pub line_order: LineOrder,

    /// Uncompressed scanline encoding.
    pub const UNCOMPRESSED: Encoding = Encoding {
        compression: .uncompressed,
        blocks: Blocks { scan_lines: {} },
        line_order: .increasing,
    };

    /// Fast lossless RLE scanline encoding.
    pub const FAST_LOSSLESS: Encoding = Encoding {
        compression: .rle,
        blocks: Blocks { scan_lines: {} },
        line_order: .increasing,
    };

    /// Compact and fast lossless ZIP16 scanline encoding (recommended default).
    pub const SMALL_FAST_LOSSLESS: Encoding = Encoding {
        compression: .zip16,
        blocks: Blocks { scan_lines: {} },
        line_order: .increasing,
    };

    /// High-compression lossless PIZ wavelet + Huffman encoding.
    pub const SMALL_LOSSLESS: Encoding = Encoding {
        compression: .piz,
        blocks: Blocks { scan_lines: {} },
        line_order: .increasing,
    };

    /// Lossy PXR24 scanline encoding (lossless for F16/U32, 24-bit for F32).
    pub const LOSSY_PXR24: Encoding = Encoding {
        compression: .pxr24,
        blocks: Blocks { scan_lines: {} },
        line_order: .increasing,
    };

    /// Lossy B44A 4x4 half-float block encoding.
    pub const LOSSY_B44A: Encoding = Encoding {
        compression: .b44a,
        blocks: Blocks { scan_lines: {} },
        line_order: .increasing,
    };

    /// Lossy DWAA 32-scanline DCT encoding.
    pub const LOSSY_DWAA: Encoding = Encoding {
        compression: .dwaa,
        blocks: Blocks { scan_lines: {} },
        line_order: .increasing,
    };

    /// Create a custom scanline `Encoding` with the specified compression method.
    pub static fn scanlines(compression: Compression): Encoding {
        return Encoding {
            compression: compression,
            blocks: Blocks { scan_lines: {} },
            line_order: .increasing,
        };
    }

    /// Create a tiled `Encoding` with the specified tile dimensions and compression method.
    pub static fn tiled(tile_size: Vec2Usize, compression: Compression): Encoding {
        return Encoding {
            compression: compression,
            blocks: Blocks { tiles: tile_size },
            line_order: .increasing,
        };
    }
}

/// Owned flat array of samples for a single image channel (`F16`, `F32`, or `U32`).
pub union(enum) FlatSamples {
    f16_samples: []F16,
    f32_samples: []f32,
    u32_samples: []u32,

    /// Allocate a zero-initialized `FlatSamples` buffer of `sample_type` with `count` elements.
    pub static fn allocZero(
        allocator: std.mem.Allocator,
        sample_type: SampleType,
        count: usize,
    ): FlatSamples ! ExrError {
        switch (sample_type) {
            .f16 => {
                let buf = unsafe { allocator.alloc(F16, count) } catch return ExrError.OutOfMemory;
                let i: usize = 0;
                while (i < count) : (i += 1) buf[i] = F16.ZERO;
                return FlatSamples { f16_samples: buf };
            },
            .f32 => {
                let buf = unsafe { allocator.alloc(f32, count) } catch return ExrError.OutOfMemory;
                @memset(buf, 0.0);
                return FlatSamples { f32_samples: buf };
            },
            .u32 => {
                let buf = unsafe { allocator.alloc(u32, count) } catch return ExrError.OutOfMemory;
                @memset(buf, 0);
                return FlatSamples { u32_samples: buf };
            },
        }
    }

    /// Return the `SampleType` of this buffer.
    pub fn sampleType(): SampleType {
        return switch (_) {
            .f16_samples => .f16,
            .f32_samples => .f32,
            .u32_samples => .u32,
        };
    }

    /// Number of samples stored.
    pub fn len(): usize {
        return switch (_) {
            .f16_samples => |s| s.len,
            .f32_samples => |s| s.len,
            .u32_samples => |s| s.len,
        };
    }

    /// Read sample at `index` as a dynamic `Sample`.
    pub fn getSample(index: usize): Sample {
        return switch (_) {
            .f16_samples => |s| Sample.fromF16(s[index]),
            .f32_samples => |s| Sample.fromF32(s[index]),
            .u32_samples => |s| Sample.fromU32(s[index]),
        };
    }

    /// Read sample at `index` converted to `f32`.
    pub fn getF32(index: usize): f32 {
        return _.getSample(index).toF32();
    }

    /// Read sample at `index` converted to `F16`.
    pub fn getF16(index: usize): F16 {
        return _.getSample(index).toF16();
    }

    /// Convert all samples into a newly allocated `[]f32`.
    pub fn toF32Slice(allocator: std.mem.Allocator): ([]f32) ! ExrError {
        const n = _.len();
        let out = unsafe { allocator.alloc(f32, n) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out[i] = _.getF32(i);
        }
        return out;
    }

    /// Deep-clone this sample buffer.
    pub fn clone(allocator: std.mem.Allocator): FlatSamples ! ExrError {
        return switch (_) {
            .f16_samples => |s| {
                const buf = unsafe { allocator.alloc(F16, s.len) } catch return ExrError.OutOfMemory;
                @memcpy(buf, s);
                return FlatSamples { f16_samples: buf };
            },
            .f32_samples => |s| {
                const buf = unsafe { allocator.alloc(f32, s.len) } catch return ExrError.OutOfMemory;
                @memcpy(buf, s);
                return FlatSamples { f32_samples: buf };
            },
            .u32_samples => |s| {
                const buf = unsafe { allocator.alloc(u32, s.len) } catch return ExrError.OutOfMemory;
                @memcpy(buf, s);
                return FlatSamples { u32_samples: buf };
            },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .f16_samples => |s| {
                if (s.len > 0) unsafe { allocator.free(s); }
            },
            .f32_samples => |s| {
                if (s.len > 0) unsafe { allocator.free(s); }
            },
            .u32_samples => |s| {
                if (s.len > 0) unsafe { allocator.free(s); }
            },
        }
        _.* = FlatSamples { f32_samples: &.{} };
    }
}

/// A single named channel with its owned flat sample data.
pub struct AnyChannel {
    pub name: Text,
    pub sample_data: FlatSamples,
    pub quantize_linearly: bool,
    pub sampling: Vec2Usize,

    /// Create an `AnyChannel` taking ownership of `sample_data` and cloning `name`.
    pub static fn new(
        allocator: std.mem.Allocator,
        name: []const u8,
        sample_data: FlatSamples,
        quantize_linearly: bool,
    ): AnyChannel ! ExrError {
        const t = Text.fromSlice(allocator, name) catch |e| return e;
        return AnyChannel {
            name: t,
            sample_data: sample_data,
            quantize_linearly: quantize_linearly,
            sampling: Vec2Usize.new(1, 1),
        };
    }

    /// Build a `ChannelDescription` matching this channel.
    pub fn toChannelDescription(allocator: std.mem.Allocator): ChannelDescription ! ExrError {
        const t = _.name.clone(allocator) catch |e| return e;
        return ChannelDescription {
            name: t,
            sample_type: _.sample_data.sampleType(),
            quantize_linearly: _.quantize_linearly,
            sampling: _.sampling,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): AnyChannel ! ExrError {
        let t = _.name.clone(allocator) catch |e| return e;
        errdefer t.deinit(allocator);
        const s = _.sample_data.clone(allocator) catch |e| return e;
        return AnyChannel {
            name: t,
            sample_data: s,
            quantize_linearly: _.quantize_linearly,
            sampling: _.sampling,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.name.deinit(allocator);
        _.sample_data.deinit(allocator);
    }
}

/// Collection of `AnyChannel`s (automatically sorted alphabetically by channel name for OpenEXR).
pub struct AnyChannels {
    pub list: []AnyChannel,

    pub static fn empty(): AnyChannels {
        return AnyChannels { list: &[] };
    }

    /// Take ownership of `channels` and sort them alphabetically by name.
    pub static fn fromOwned(channels: []AnyChannel): AnyChannels {
        let ac = AnyChannels { list: channels };
        ac.sortByName();
        return ac;
    }

    pub fn sortByName(*_) {
        if (_.list.len <= 1) return;
        let i: usize = 1;
        while (i < _.list.len) : (i += 1) {
            const key = _.list[i];
            let j: usize = i;
            while (j > 0 && _.list[j - 1].name.order(key.name) == .gt) {
                _.list[j] = _.list[j - 1];
                j -= 1;
            }
            _.list[j] = key;
        }
    }

    pub fn len(): usize {
        return _.list.len;
    }

    pub fn findIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.list.len) : (i += 1) {
            if (_.list[i].name.eqlSlice(name)) return i;
        }
        return null;
    }

    pub fn findIndexCaseInsensitive(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.list.len) : (i += 1) {
            if (_.list[i].name.eqCaseInsensitive(name)) return i;
        }
        return null;
    }

    pub fn findChannel(name: []const u8): AnyChannel? {
        if (idx := _.findIndex(name)) return _.list[idx];
        return null;
    }

    /// Build a header `ChannelList` describing all channels in this collection.
    pub fn toChannelList(allocator: std.mem.Allocator): ChannelList ! ExrError {
        let descs = unsafe { allocator.alloc(ChannelDescription, _.list.len) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < i) : (j += 1) descs[j].deinit(allocator);
            unsafe { allocator.free(descs); }
        }
        while (i < _.list.len) : (i += 1) {
            descs[i] = _.list[i].toChannelDescription(allocator) catch |e| return e;
        }
        return ChannelList.fromOwned(descs);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.list.len) : (i += 1) {
            _.list[i].deinit(allocator);
        }
        if (_.list.len > 0) unsafe { allocator.free(_.list); }
        _.list = &[];
    }
}

/// A single flat image layer containing dimensions, encoding, attributes, and `AnyChannels`.
pub struct Layer {
    pub channel_data: AnyChannels,
    pub attributes: LayerAttributes,
    pub size: Vec2Usize,
    pub encoding: Encoding,

    pub static fn new(
        size: Vec2Usize,
        attributes: LayerAttributes,
        encoding: Encoding,
        channels: AnyChannels,
    ): Layer {
        return Layer {
            channel_data: channels,
            attributes: attributes,
            size: size,
            encoding: encoding,
        };
    }

    /// Build a `Header` corresponding to this layer and shared `ImageAttributes`.
    pub fn toHeader(
        allocator: std.mem.Allocator,
        shared_attributes: ImageAttributes,
    ): Header ! ExrError {
        let cl = _.channel_data.toChannelList(allocator) catch |e| return e;
        errdefer cl.deinit(allocator);
        let sh = shared_attributes.clone(allocator) catch |e| return e;
        errdefer sh.deinit(allocator);
        let ow = _.attributes.clone(allocator) catch |e| return e;
        errdefer ow.deinit(allocator);

        let h = Header {
            channels: cl,
            compression: _.encoding.compression,
            blocks: _.encoding.blocks.toBlockDescription(),
            line_order: _.encoding.line_order,
            layer_size: _.size,
            shared_attributes: sh,
            own_attributes: ow,
            chunk_count: 0,
            deep: false,
            deep_data_version: null,
            max_samples_per_pixel: null,
        };
        h.refreshChunkCount();
        return h;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.channel_data.deinit(allocator);
        _.attributes.deinit(allocator);
    }
}

/// Multi-layer flat OpenEXR image containing shared `ImageAttributes` and one or more `Layer`s.
pub struct FlatImage {
    pub attributes: ImageAttributes,
    pub layers: []Layer,

    pub static fn fromSingleLayer(
        allocator: std.mem.Allocator,
        attributes: ImageAttributes,
        layer: Layer,
    ): FlatImage ! ExrError {
        let slice = unsafe { allocator.alloc(Layer, 1) } catch return ExrError.OutOfMemory;
        slice[0] = layer;
        return FlatImage {
            attributes: attributes,
            layers: slice,
        };
    }

    pub static fn fromLayers(attributes: ImageAttributes, layers: []Layer): FlatImage {
        return FlatImage {
            attributes: attributes,
            layers: layers,
        };
    }

    /// Build complete `MetaData` for all layers in this image.
    pub fn toMetaData(allocator: std.mem.Allocator): MetaData ! ExrError {
        if (_.layers.len == 0) return ExrError.InvalidHeader;
        let headers = unsafe { allocator.alloc(Header, _.layers.len) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < i) : (j += 1) headers[j].deinit(allocator);
            unsafe { allocator.free(headers); }
        }
        while (i < _.layers.len) : (i += 1) {
            headers[i] = _.layers[i].toHeader(allocator, _.attributes) catch |e| return e;
        }
        return MetaData.fromHeaders(headers) catch |e| {
            let j: usize = 0;
            while (j < headers.len) : (j += 1) headers[j].deinit(allocator);
            unsafe { allocator.free(headers); }
            return e;
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
        let i: usize = 0;
        while (i < _.layers.len) : (i += 1) {
            _.layers[i].deinit(allocator);
        }
        if (_.layers.len > 0) unsafe { allocator.free(_.layers); }
        _.layers = &[];
    }
}

/// High-level single-layer RGBA (`f32`) OpenEXR image.
pub struct RgbaImage {
    pub attributes: ImageAttributes,
    pub layer_attributes: LayerAttributes,
    pub encoding: Encoding,
    pub pixels: PixelVecRgbaF32,

    pub fn width(): usize {
        return _.pixels.resolution.x;
    }

    pub fn height(): usize {
        return _.pixels.resolution.y;
    }

    pub fn getPixel(x: usize, y: usize): RgbaF32 {
        return _.pixels.getPixel(x, y);
    }

    pub fn setPixel(*_, x: usize, y: usize, pixel: RgbaF32) {
        _.pixels.setPixel(x, y, pixel);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
        _.layer_attributes.deinit(allocator);
        _.pixels.deinit(allocator);
    }
}

/// High-level single-layer RGB (`f32`) OpenEXR image.
pub struct RgbImage {
    pub attributes: ImageAttributes,
    pub layer_attributes: LayerAttributes,
    pub encoding: Encoding,
    pub pixels: PixelVecRgbF32,

    pub fn width(): usize {
        return _.pixels.resolution.x;
    }

    pub fn height(): usize {
        return _.pixels.resolution.y;
    }

    pub fn getPixel(x: usize, y: usize): RgbF32 {
        return _.pixels.getPixel(x, y);
    }

    pub fn setPixel(*_, x: usize, y: usize, pixel: RgbF32) {
        _.pixels.setPixel(x, y, pixel);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
        _.layer_attributes.deinit(allocator);
        _.pixels.deinit(allocator);
    }
}
