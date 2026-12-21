// Fluent OpenEXR writer builder and multi-resolution (MipMap / RipMap) tiled EXR writer.
// Ported from crates.io/exr@1.74.3 `src/image/write/channels.rs`, `layers.rs`, `samples.rs`.

const std = @import("std");
import { ExrError } from "../../error.cp";
import { Vec2Usize, RoundingMode } from "../../math.cp";
import { writeFileBytes } from "../../io.cp";
import {
    Compression,
    LineOrder,
    LevelMode,
    TileDescription,
    SampleType,
    ChannelDescription,
    ChannelList,
} from "../../meta/attribute.cp";
import { Header, ImageAttributes, LayerAttributes } from "../../meta/header.cp";
import { MetaData } from "../../meta/mod.cp";
import { BlockIndex, UncompressedBlock } from "../../block/mod.cp";
import { BlockWriter } from "../../block/writer.cp";
import { expectedBlockByteSize } from "../../compression/optimize_bytes.cp";
import { RgbF32, RgbaF32 } from "../recursive.cp";
import { Encoding, FlatSamples, FlatImage, Layer } from "../mod.cp";
import { Levels, LevelData } from "../levels.cp";
import { MultiLevelChannel, MultiLevelLayer } from "../read/levels.cp";
import {
    writeFlatImageToBuffer,
    writeRgbaF32ToBuffer,
    writeRgbF32ToBuffer,
} from "./mod.cp";

/// Fluent builder for encoding OpenEXR images with configurable compression, tiling, and sample type.
pub struct WriteBuilder {
    pub encoding: Encoding,
    pub sample_type: SampleType,
    pub strict: bool,

    pub static fn init(): WriteBuilder {
        return WriteBuilder {
            encoding: Encoding.SMALL_FAST_LOSSLESS,
            sample_type: .f32,
            strict: true,
        };
    }

    pub fn withCompression(comp: Compression): WriteBuilder {
        return WriteBuilder {
            encoding: Encoding {
                compression: comp,
                blocks: _.encoding.blocks,
                line_order: _.encoding.line_order,
            },
            sample_type: _.sample_type,
            strict: _.strict,
        };
    }

    pub fn withEncoding(enc: Encoding): WriteBuilder {
        return WriteBuilder {
            encoding: enc,
            sample_type: _.sample_type,
            strict: _.strict,
        };
    }

    pub fn withTiles(tile_size: Vec2Usize): WriteBuilder {
        return WriteBuilder {
            encoding: Encoding {
                compression: _.encoding.compression,
                blocks: .{ tiles: tile_size },
                line_order: _.encoding.line_order,
            },
            sample_type: _.sample_type,
            strict: _.strict,
        };
    }

    pub fn withLineOrder(order: LineOrder): WriteBuilder {
        return WriteBuilder {
            encoding: Encoding {
                compression: _.encoding.compression,
                blocks: _.encoding.blocks,
                line_order: order,
            },
            sample_type: _.sample_type,
            strict: _.strict,
        };
    }

    pub fn withSampleType(st: SampleType): WriteBuilder {
        return WriteBuilder {
            encoding: _.encoding,
            sample_type: st,
            strict: _.strict,
        };
    }

    pub fn nonStrict(): WriteBuilder {
        return WriteBuilder {
            encoding: _.encoding,
            sample_type: _.sample_type,
            strict: false,
        };
    }

    /// Encode an `RgbaF32` pixel slice to an owned OpenEXR byte buffer.
    pub fn rgbaToBuffer(
        allocator: std.mem.Allocator,
        resolution: Vec2Usize,
        pixels: []const RgbaF32,
    ): ([]u8) ! ExrError {
        return writeRgbaF32ToBuffer(allocator, resolution, pixels, _.encoding, _.sample_type);
    }

    /// Encode an `RgbF32` pixel slice to an owned OpenEXR byte buffer.
    pub fn rgbToBuffer(
        allocator: std.mem.Allocator,
        resolution: Vec2Usize,
        pixels: []const RgbF32,
    ): ([]u8) ! ExrError {
        return writeRgbF32ToBuffer(allocator, resolution, pixels, _.encoding, _.sample_type);
    }

    /// Encode a `FlatImage` to an owned OpenEXR byte buffer.
    pub fn flatImageToBuffer(allocator: std.mem.Allocator, image: FlatImage): ([]u8) ! ExrError {
        return writeFlatImageToBuffer(allocator, image, _.strict);
    }

    /// Encode an `RgbaF32` pixel slice directly to a file on disk.
    pub fn rgbaToFile(
        allocator: std.mem.Allocator,
        path: []const u8,
        resolution: Vec2Usize,
        pixels: []const RgbaF32,
    ): void ! ExrError {
        const bytes = _.rgbaToBuffer(allocator, resolution, pixels) catch |e| return e;
        defer { unsafe { allocator.free(bytes); } }
        return writeFileBytes(path, bytes);
    }

    /// Encode an `RgbF32` pixel slice directly to a file on disk.
    pub fn rgbToFile(
        allocator: std.mem.Allocator,
        path: []const u8,
        resolution: Vec2Usize,
        pixels: []const RgbF32,
    ): void ! ExrError {
        const bytes = _.rgbToBuffer(allocator, resolution, pixels) catch |e| return e;
        defer { unsafe { allocator.free(bytes); } }
        return writeFileBytes(path, bytes);
    }
}

/// Convenience entry point for building an OpenEXR write operation.
pub fn write(): WriteBuilder {
    return WriteBuilder.init();
}

/// Encode a `MultiLevelLayer` (singular, mipmap, or ripmap tiled pyramid) into an OpenEXR byte buffer.
pub fn writeMultiLevelLayerToBuffer(
    allocator: std.mem.Allocator,
    layer: MultiLevelLayer,
    tile_size: Vec2Usize,
    rounding_mode: RoundingMode,
    compression: Compression,
): ([]u8) ! ExrError {
    if (layer.channels.len == 0) return ExrError.InvalidChannelList;

    // Build sorted channel descriptions and index mapping
    let descs = unsafe { allocator.alloc(ChannelDescription, layer.channels.len) } catch return ExrError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) : (j += 1) descs[j].deinit(allocator);
        unsafe { allocator.free(descs); }
    }

    while (built < layer.channels.len) : (built += 1) {
        const ch = layer.channels[built];
        const base = ch.levels.baseLevel() orelse return ExrError.InvalidHeader;
        const cname = ch.name.clone(allocator) catch |e| return e;
        descs[built] = ChannelDescription.new(cname, base.samples.sampleType(), false);
    }

    let cl = ChannelList.fromOwned(descs);
    const td = TileDescription.new(tile_size, layer.level_mode, rounding_mode);
    let header = Header.newTiled(layer.base_size, td, cl, compression);

    let meta = MetaData.fromSingleHeader(allocator, header) catch |e| {
        header.deinit(allocator);
        return e;
    };
    defer meta.deinit(allocator);

    let bw = BlockWriter.init(allocator, meta, true) catch |e| return e;
    defer bw.deinit();

    const geoms = meta.enumerateBlockGeometries(allocator) catch |e| return e;
    defer { unsafe { allocator.free(geoms); } }

    for (g of geoms) {
        const hdr = meta.headers[0];
        const idx = BlockIndex {
            layer: 0,
            level: g.level,
            pixel_position: g.pixel_position,
            pixel_size: g.pixel_size,
        };
        const bounds = idx.toAbsoluteBounds(hdr.own_attributes.layer_position);
        const byte_len = expectedBlockByteSize(hdr.channels, bounds) catch |e| return e;

        let buf = unsafe { allocator.alloc(u8, byte_len) } catch return ExrError.OutOfMemory;
        @memset(buf, 0);

        let block = UncompressedBlock { index: idx, data: buf };
        defer block.deinit(allocator);

        const lines = block.enumerateLines(allocator, hdr) catch |e| return e;
        defer { unsafe { allocator.free(lines); } }

        for (lr of lines) {
            const hdr_ch_name = hdr.channels.list[lr.location.channel].name.slice();
            const src_ch = layer.findChannel(hdr_ch_name) orelse return ExrError.InvalidChannelList;
            const lvl = src_ch.levels.getLevel(lr.location.level.x, lr.location.level.y) orelse return ExrError.InvalidChunk;

            const start_idx = lr.location.position.y * lvl.size.x + lr.location.position.x;
            const end_idx = start_idx + lr.location.sample_count;
            let line_mut = block.lineRefMut(lr);

            switch (lvl.samples) {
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
