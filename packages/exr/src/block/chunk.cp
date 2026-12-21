// OpenEXR compressed chunk structures and binary serialization/deserialization.
// Ported from crates.io/exr@1.74.3 `src/block/chunk.rs`.

const std = @import("std");
import { ExrError, i32ToUsize, usizeToI32, i64ToUsize } from "../error.cp";
import { Vec2Usize } from "../math.cp";
import { SliceReader, BufferWriter } from "../io.cp";
import { MetaData, TileCoordinates } from "../meta/mod.cp";
import { Header } from "../meta/header.cp";

/// Compressed flat scanline chunk payload.
pub struct CompressedScanLineBlock {
    /// Minimum Y coordinate (in data-window space) of the first scanline in this block.
    pub y_coordinate: i32,
    /// Compressed (or verbatim uncompressed) little-endian pixel bytes.
    pub compressed_pixels_le: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.compressed_pixels_le.len > 0) unsafe { allocator.free(_.compressed_pixels_le); }
        _.compressed_pixels_le = &[];
    }
}

/// Compressed flat tile chunk payload.
pub struct CompressedTileBlock {
    /// Tile index `(tile_x, tile_y)` and mipmap/ripmap level `(level_x, level_y)`.
    pub coordinates: TileCoordinates,
    /// Compressed (or verbatim uncompressed) little-endian pixel bytes.
    pub compressed_pixels_le: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.compressed_pixels_le.len > 0) unsafe { allocator.free(_.compressed_pixels_le); }
        _.compressed_pixels_le = &[];
    }
}

/// Compressed deep scanline chunk payload.
pub struct CompressedDeepScanLineBlock {
    pub y_coordinate: i32,
    pub decompressed_sample_data_size: usize,
    pub compressed_pixel_offset_table: []u8,
    pub compressed_sample_data_le: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.compressed_pixel_offset_table.len > 0) unsafe { allocator.free(_.compressed_pixel_offset_table); }
        if (_.compressed_sample_data_le.len > 0) unsafe { allocator.free(_.compressed_sample_data_le); }
        _.compressed_pixel_offset_table = &[];
        _.compressed_sample_data_le = &[];
    }
}

/// Compressed deep tile chunk payload.
pub struct CompressedDeepTileBlock {
    pub coordinates: TileCoordinates,
    pub decompressed_sample_data_size: usize,
    pub compressed_pixel_offset_table: []u8,
    pub compressed_sample_data_le: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.compressed_pixel_offset_table.len > 0) unsafe { allocator.free(_.compressed_pixel_offset_table); }
        if (_.compressed_sample_data_le.len > 0) unsafe { allocator.free(_.compressed_sample_data_le); }
        _.compressed_pixel_offset_table = &[];
        _.compressed_sample_data_le = &[];
    }
}

/// Tagged union of all four OpenEXR compressed block variants.
pub union(enum) CompressedBlock {
    scan_line: CompressedScanLineBlock,
    tile: CompressedTileBlock,
    deep_scan_line: CompressedDeepScanLineBlock,
    deep_tile: CompressedDeepTileBlock,

    pub fn isDeep(): bool {
        return _ == .deep_scan_line || _ == .deep_tile;
    }

    pub fn isTiled(): bool {
        return _ == .tile || _ == .deep_tile;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .scan_line => |*b| b.deinit(allocator),
            .tile => |*b| b.deinit(allocator),
            .deep_scan_line => |*b| b.deinit(allocator),
            .deep_tile => |*b| b.deinit(allocator),
        }
    }
}

/// A single OpenEXR file chunk: belongs to part `layer_index` and contains a `CompressedBlock`.
pub struct Chunk {
    pub layer_index: usize,
    pub compressed_block: CompressedBlock,

    /// Read a single `Chunk` from `reader` using `meta_data` to determine part count and block format.
    pub static fn read(
        allocator: std.mem.Allocator,
        reader: *SliceReader,
        meta_data: MetaData,
    ): Chunk ! ExrError {
        let layer_index: usize = 0;
        if (meta_data.requirements.is_multilayer) {
            const raw_part = reader.readI32Le() catch |e| return e;
            layer_index = i32ToUsize(raw_part) catch return ExrError.InvalidChunk;
        }
        if (layer_index >= meta_data.headers.len) return ExrError.InvalidChunk;

        const header = meta_data.headers[layer_index];
        const block = readCompressedBlock(allocator, reader, header) catch |e| return e;
        return Chunk {
            layer_index: layer_index,
            compressed_block: block,
        };
    }

    /// Write this `Chunk` to `writer` (writing the part number prefix if `is_multilayer == true`).
    pub fn write(writer: *BufferWriter, is_multilayer: bool): void ! ExrError {
        if (is_multilayer) {
            const part_i32 = usizeToI32(_.layer_index) catch return ExrError.IntegerOverflow;
            writer.writeI32Le(part_i32) catch |e| return e;
        }
        return writeCompressedBlock(writer, _.compressed_block);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.compressed_block.deinit(allocator);
    }
}

/// Read the compressed block payload according to `header.blockType()`.
fn readCompressedBlock(
    allocator: std.mem.Allocator,
    reader: *SliceReader,
    header: Header,
): CompressedBlock ! ExrError {
    if (header.deep) {
        if (header.isTiled()) {
            const tx = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;
            const ty = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;
            const lx = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;
            const ly = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;

            const offset_tbl_size = i64ToUsize(reader.readI64Le() catch |e| return e) catch return ExrError.InvalidChunk;
            const sample_cmp_size = i64ToUsize(reader.readI64Le() catch |e| return e) catch return ExrError.InvalidChunk;
            const sample_unc_size = i64ToUsize(reader.readI64Le() catch |e| return e) catch return ExrError.InvalidChunk;

            const offset_tbl = reader.readAlloc(allocator, offset_tbl_size) catch |e| return e;
            errdefer { unsafe { allocator.free(offset_tbl); } }
            const sample_data = reader.readAlloc(allocator, sample_cmp_size) catch |e| return e;

            return CompressedBlock {
                deep_tile: CompressedDeepTileBlock {
                    coordinates: TileCoordinates.new(tx, ty, lx, ly),
                    decompressed_sample_data_size: sample_unc_size,
                    compressed_pixel_offset_table: offset_tbl,
                    compressed_sample_data_le: sample_data,
                },
            };
        } else {
            const y_coord = reader.readI32Le() catch |e| return e;
            const offset_tbl_size = i64ToUsize(reader.readI64Le() catch |e| return e) catch return ExrError.InvalidChunk;
            const sample_cmp_size = i64ToUsize(reader.readI64Le() catch |e| return e) catch return ExrError.InvalidChunk;
            const sample_unc_size = i64ToUsize(reader.readI64Le() catch |e| return e) catch return ExrError.InvalidChunk;

            const offset_tbl = reader.readAlloc(allocator, offset_tbl_size) catch |e| return e;
            errdefer { unsafe { allocator.free(offset_tbl); } }
            const sample_data = reader.readAlloc(allocator, sample_cmp_size) catch |e| return e;

            return CompressedBlock {
                deep_scan_line: CompressedDeepScanLineBlock {
                    y_coordinate: y_coord,
                    decompressed_sample_data_size: sample_unc_size,
                    compressed_pixel_offset_table: offset_tbl,
                    compressed_sample_data_le: sample_data,
                },
            };
        }
    }

    if (header.isTiled()) {
        const tx = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;
        const ty = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;
        const lx = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;
        const ly = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;
        const data_len = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;
        const pixels = reader.readAlloc(allocator, data_len) catch |e| return e;

        return CompressedBlock {
            tile: CompressedTileBlock {
                coordinates: TileCoordinates.new(tx, ty, lx, ly),
                compressed_pixels_le: pixels,
            },
        };
    }

    const y_coord = reader.readI32Le() catch |e| return e;
    const data_len = i32ToUsize(reader.readI32Le() catch |e| return e) catch return ExrError.InvalidChunk;
    const pixels = reader.readAlloc(allocator, data_len) catch |e| return e;

    return CompressedBlock {
        scan_line: CompressedScanLineBlock {
            y_coordinate: y_coord,
            compressed_pixels_le: pixels,
        },
    };
}

/// Write a `CompressedBlock` payload to `writer`.
fn writeCompressedBlock(writer: *BufferWriter, block: CompressedBlock): void ! ExrError {
    switch (block) {
        .scan_line => |b| {
            writer.writeI32Le(b.y_coordinate) catch |e| return e;
            const len_i32 = usizeToI32(b.compressed_pixels_le.len) catch return ExrError.IntegerOverflow;
            writer.writeI32Le(len_i32) catch |e| return e;
            return writer.writeSlice(b.compressed_pixels_le);
        },
        .tile => |b| {
            writer.writeI32Le(usizeToI32(b.coordinates.tile_index.x) catch return ExrError.IntegerOverflow) catch |e| return e;
            writer.writeI32Le(usizeToI32(b.coordinates.tile_index.y) catch return ExrError.IntegerOverflow) catch |e| return e;
            writer.writeI32Le(usizeToI32(b.coordinates.level_index.x) catch return ExrError.IntegerOverflow) catch |e| return e;
            writer.writeI32Le(usizeToI32(b.coordinates.level_index.y) catch return ExrError.IntegerOverflow) catch |e| return e;
            const len_i32 = usizeToI32(b.compressed_pixels_le.len) catch return ExrError.IntegerOverflow;
            writer.writeI32Le(len_i32) catch |e| return e;
            return writer.writeSlice(b.compressed_pixels_le);
        },
        .deep_scan_line => |b| {
            writer.writeI32Le(b.y_coordinate) catch |e| return e;
            writer.writeI64Le(b.compressed_pixel_offset_table.len as i64) catch |e| return e;
            writer.writeI64Le(b.compressed_sample_data_le.len as i64) catch |e| return e;
            writer.writeI64Le(b.decompressed_sample_data_size as i64) catch |e| return e;
            writer.writeSlice(b.compressed_pixel_offset_table) catch |e| return e;
            return writer.writeSlice(b.compressed_sample_data_le);
        },
        .deep_tile => |b| {
            writer.writeI32Le(usizeToI32(b.coordinates.tile_index.x) catch return ExrError.IntegerOverflow) catch |e| return e;
            writer.writeI32Le(usizeToI32(b.coordinates.tile_index.y) catch return ExrError.IntegerOverflow) catch |e| return e;
            writer.writeI32Le(usizeToI32(b.coordinates.level_index.x) catch return ExrError.IntegerOverflow) catch |e| return e;
            writer.writeI32Le(usizeToI32(b.coordinates.level_index.y) catch return ExrError.IntegerOverflow) catch |e| return e;
            writer.writeI64Le(b.compressed_pixel_offset_table.len as i64) catch |e| return e;
            writer.writeI64Le(b.compressed_sample_data_le.len as i64) catch |e| return e;
            writer.writeI64Le(b.decompressed_sample_data_size as i64) catch |e| return e;
            writer.writeSlice(b.compressed_pixel_offset_table) catch |e| return e;
            return writer.writeSlice(b.compressed_sample_data_le);
        },
    }
}
