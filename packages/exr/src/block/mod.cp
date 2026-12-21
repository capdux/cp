// OpenEXR UncompressedBlock, BlockIndex, and chunk <-> block compression/decompression bridge.
// Ported from crates.io/exr@1.74.3 `src/block/mod.rs`.

const std = @import("std");
import { ExrError, i32ToUsize, usizeToI32 } from "../error.cp";
import { Vec2Usize, Vec2I32, minUsize } from "../math.cp";
import { IntegerBounds } from "../meta/attribute.cp";
import { Header } from "../meta/header.cp";
import { MetaData, TileCoordinates, computeLevelSize, calculateBlockSize } from "../meta/mod.cp";
import { compressImageSection, decompressImageSection } from "../compression/mod.cp";
import {
    Chunk,
    CompressedBlock,
    CompressedScanLineBlock,
    CompressedTileBlock,
} from "./chunk.cp";
import { LineRange, LineRef, LineRefMut, enumerateBlockLines } from "./lines.cp";

/// Exact location and dimensions of an uncompressed block inside an OpenEXR image.
pub struct BlockIndex {
    /// Index of the part/layer in `MetaData.headers`.
    pub layer: usize,
    /// Mipmap / ripmap level index (`(0, 0)` for scanlines or base resolution).
    pub level: Vec2Usize,
    /// Pixel offset `(x, y)` from the top-left corner of the data window at this level.
    pub pixel_position: Vec2Usize,
    /// Pixel dimensions `(width, height)` of this block.
    pub pixel_size: Vec2Usize,

    /// Convert to `IntegerBounds` in absolute OpenEXR data-window coordinates.
    pub fn toAbsoluteBounds(data_window_origin: Vec2I32): IntegerBounds {
        return IntegerBounds {
            position: Vec2I32.new(
                data_window_origin.x + (_.pixel_position.x as i32),
                data_window_origin.y + (_.pixel_position.y as i32),
            ),
            size: _.pixel_size,
        };
    }

    pub fn eql(other: BlockIndex): bool {
        return _.layer == other.layer &&
            _.level.eql(other.level) &&
            _.pixel_position.eql(other.pixel_position) &&
            _.pixel_size.eql(other.pixel_size);
    }
}

/// An uncompressed flat image block (either a scanline group or a tile) in native-endian format.
pub struct UncompressedBlock {
    pub index: BlockIndex,
    pub data: []u8,

    /// Decompress a `Chunk` into an `UncompressedBlock`.
    pub static fn decompressChunk(
        allocator: std.mem.Allocator,
        chunk: Chunk,
        meta_data: MetaData,
        pedantic: bool,
    ): UncompressedBlock ! ExrError {
        if (chunk.layer_index >= meta_data.headers.len) return ExrError.InvalidChunk;
        const header = meta_data.headers[chunk.layer_index];

        switch (chunk.compressed_block) {
            .scan_line => |sl| {
                const dw_y = header.own_attributes.layer_position.y;
                if (sl.y_coordinate < dw_y) return ExrError.InvalidChunk;
                const rel_y = i32ToUsize(sl.y_coordinate - dw_y) catch return ExrError.InvalidChunk;
                if (rel_y >= header.layer_size.y) return ExrError.InvalidChunk;

                const lines_per_block = header.compression.scanLinesPerBlock();
                const block_h = minUsize(lines_per_block, header.layer_size.y - rel_y);
                const idx = BlockIndex {
                    layer: chunk.layer_index,
                    level: Vec2Usize.zero(),
                    pixel_position: Vec2Usize.new(0, rel_y),
                    pixel_size: Vec2Usize.new(header.layer_size.x, block_h),
                };

                const bounds = idx.toAbsoluteBounds(header.own_attributes.layer_position);
                const data = decompressImageSection(
                    allocator,
                    header,
                    sl.compressed_pixels_le,
                    bounds,
                    pedantic,
                ) catch |e| return e;

                return UncompressedBlock { index: idx, data: data };
            },
            .tile => |tl| {
                const td = header.blocks.tileDescription() orelse return ExrError.InvalidChunk;
                const lvl_w = computeLevelSize(td.rounding_mode, header.layer_size.x, tl.coordinates.level_index.x);
                const lvl_h = computeLevelSize(td.rounding_mode, header.layer_size.y, tl.coordinates.level_index.y);

                const px_x = tl.coordinates.tile_index.x * td.tile_size.x;
                const px_y = tl.coordinates.tile_index.y * td.tile_size.y;
                if (px_x >= lvl_w || px_y >= lvl_h) return ExrError.InvalidChunk;

                const tw = calculateBlockSize(lvl_w, td.tile_size.x, tl.coordinates.tile_index.x);
                const th = calculateBlockSize(lvl_h, td.tile_size.y, tl.coordinates.tile_index.y);

                const idx = BlockIndex {
                    layer: chunk.layer_index,
                    level: tl.coordinates.level_index,
                    pixel_position: Vec2Usize.new(px_x, px_y),
                    pixel_size: Vec2Usize.new(tw, th),
                };

                const bounds = idx.toAbsoluteBounds(header.own_attributes.layer_position);
                const data = decompressImageSection(
                    allocator,
                    header,
                    tl.compressed_pixels_le,
                    bounds,
                    pedantic,
                ) catch |e| return e;

                return UncompressedBlock { index: idx, data: data };
            },
            .deep_scan_line, .deep_tile => return ExrError.NotSupported,
        }
    }

    /// Compress this `UncompressedBlock` into a wire-ready `Chunk`.
    pub fn compressToChunk(
        allocator: std.mem.Allocator,
        headers: []const Header,
    ): Chunk ! ExrError {
        if (_.index.layer >= headers.len) return ExrError.InvalidChunk;
        const header = headers[_.index.layer];
        const bounds = _.index.toAbsoluteBounds(header.own_attributes.layer_position);

        const compressed = compressImageSection(
            allocator,
            header,
            _.data,
            bounds,
        ) catch |e| return e;

        switch (header.blocks) {
            .scan_lines => {
                const y_coord = header.own_attributes.layer_position.y + (usizeToI32(_.index.pixel_position.y) catch {
                    unsafe { allocator.free(compressed); }
                    return ExrError.IntegerOverflow;
                });
                return Chunk {
                    layer_index: _.index.layer,
                    compressed_block: CompressedBlock {
                        scan_line: CompressedScanLineBlock {
                            y_coordinate: y_coord,
                            compressed_pixels_le: compressed,
                        },
                    },
                };
            },
            .tiles => |td| {
                const tile_x = _.index.pixel_position.x / td.tile_size.x;
                const tile_y = _.index.pixel_position.y / td.tile_size.y;
                return Chunk {
                    layer_index: _.index.layer,
                    compressed_block: CompressedBlock {
                        tile: CompressedTileBlock {
                            coordinates: TileCoordinates.new(tile_x, tile_y, _.index.level.x, _.index.level.y),
                            compressed_pixels_le: compressed,
                        },
                    },
                };
            },
        }
    }

    /// Enumerate all horizontal channel lines contained in this block.
    pub fn enumerateLines(
        allocator: std.mem.Allocator,
        header: Header,
    ): ([]LineRange) ! ExrError {
        return enumerateBlockLines(
            allocator,
            _.index.layer,
            _.index.level,
            header.channels,
            _.index.pixel_position,
            _.index.pixel_size,
            header.own_attributes.layer_position.y,
        );
    }

    /// Borrow a `LineRef` for a given `LineRange`.
    pub fn lineRef(range: LineRange): LineRef {
        return LineRef {
            location: range.location,
            sample_type: range.sample_type,
            bytes: _.data[range.byte_start..range.byte_end],
        };
    }

    /// Borrow a `LineRefMut` for a given `LineRange`.
    pub fn lineRefMut(*_, range: LineRange): LineRefMut {
        return LineRefMut {
            location: range.location,
            sample_type: range.sample_type,
            bytes: _.data[range.byte_start..range.byte_end],
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.data.len > 0) unsafe { allocator.free(_.data); }
        _.data = &[];
    }
}
