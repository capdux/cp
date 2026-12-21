// OpenEXR MetaData, Requirements, Version, OffsetTables, and block/level geometry calculations.
// Ported from crates.io/exr@1.74.3 `src/meta/mod.rs`.

const std = @import("std");
import {
    ExrError,
    checkedAddUsize,
    checkedMulUsize,
} from "../error.cp";
import { Vec2Usize, Vec2I32, RoundingMode, minUsize } from "../math.cp";
import { SliceReader, BufferWriter } from "../io.cp";
import {
    Compression,
    LineOrder,
    LevelMode,
    TileDescription,
    MAX_TEXT_LEN_SHORT,
    MAX_TEXT_LEN_LONG,
} from "./attribute.cp";
import { Header, BlockDescription, computeTiledChunkCount } from "./header.cp";

/// Four-byte OpenEXR magic number (`0x76, 0x2F, 0x31, 0x01` = 20000630 little-endian).
pub const MAGIC_NUMBER: [4]u8 = [0x76, 0x2F, 0x31, 0x01];

/// Supported OpenEXR file format version number.
pub const VERSION_NUMBER: u8 = 2;

/// Version flags bitmask constants (bytes 4..7 of an OpenEXR file).
pub const FLAG_SINGLE_TILED: u32 = 0x0000_0200;
pub const FLAG_LONG_NAMES: u32 = 0x0000_0400;
pub const FLAG_DEEP_DATA: u32 = 0x0000_0800;
pub const FLAG_MULTIPART: u32 = 0x0000_1000;
pub const FLAG_KNOWN_MASK: u32 = FLAG_SINGLE_TILED | FLAG_LONG_NAMES | FLAG_DEEP_DATA | FLAG_MULTIPART;

/// File format version and feature flags decoded from bytes `0..8` of an OpenEXR file.
pub struct Requirements {
    /// Must be `2` for OpenEXR 2.x files.
    pub file_format_version: u8,
    /// `true` if the file has a single tiled part (bit 9).
    pub is_single_layer_and_tiled: bool,
    /// `true` if attribute or channel names may be up to 255 bytes instead of 31 (bit 10).
    pub has_long_names: bool,
    /// `true` if the file contains deep scanline or deep tile data (bit 11).
    pub has_deep_data: bool,
    /// `true` if the file contains multiple parts/headers (bit 12).
    pub is_multilayer: bool,

    /// Derive `Requirements` from a slice of `Header`s prior to writing.
    pub static fn fromHeaders(headers: []const Header): Requirements ! ExrError {
        if (headers.len == 0) return ExrError.InvalidHeader;
        const is_multilayer = headers.len > 1;
        let has_deep = false;
        let has_long = false;
        for (h of headers) {
            if (h.deep) has_deep = true;
            if (h.hasLongNames()) has_long = true;
        }
        const is_single_tiled = !is_multilayer && !has_deep && headers[0].isTiled();
        return Requirements {
            file_format_version: VERSION_NUMBER,
            is_single_layer_and_tiled: is_single_tiled,
            has_long_names: has_long,
            has_deep_data: has_deep,
            is_multilayer: is_multilayer,
        };
    }

    /// Maximum permitted identifier length (31 or 255 bytes).
    pub fn maxNameLen(): usize {
        return if (_.has_long_names) MAX_TEXT_LEN_LONG else MAX_TEXT_LEN_SHORT;
    }

    /// Encode version byte and feature flags into the 32-bit version field.
    pub fn toVersionField(): u32 {
        let bits: u32 = _.file_format_version as u32;
        if (_.is_single_layer_and_tiled) bits |= FLAG_SINGLE_TILED;
        if (_.has_long_names) bits |= FLAG_LONG_NAMES;
        if (_.has_deep_data) bits |= FLAG_DEEP_DATA;
        if (_.is_multilayer) bits |= FLAG_MULTIPART;
        return bits;
    }

    /// Read and validate the 4-byte magic number and 4-byte version/flags field.
    pub static fn read(reader: *SliceReader, strict: bool): Requirements ! ExrError {
        const magic = reader.readSlice(4) catch |e| return e;
        if (!std.mem.eql(u8, magic, &MAGIC_NUMBER)) {
            return ExrError.InvalidMagicOrVersion;
        }

        const field = reader.readU32Le() catch |e| return e;
        const version: u8 = (field & 0xFF) as u8;
        if (version != VERSION_NUMBER) {
            return ExrError.InvalidMagicOrVersion;
        }

        const flags = field & 0xFFFF_FF00;
        if (strict && (flags & ~FLAG_KNOWN_MASK) != 0) {
            return ExrError.NotSupported;
        }

        const req = Requirements {
            file_format_version: version,
            is_single_layer_and_tiled: (field & FLAG_SINGLE_TILED) != 0,
            has_long_names: (field & FLAG_LONG_NAMES) != 0,
            has_deep_data: (field & FLAG_DEEP_DATA) != 0,
            is_multilayer: (field & FLAG_MULTIPART) != 0,
        };

        // Spec: single_layer_and_tiled cannot be combined with multilayer or deep_data
        if (req.is_single_layer_and_tiled && (req.is_multilayer || req.has_deep_data)) {
            if (strict) return ExrError.InvalidMagicOrVersion;
        }

        return req;
    }

    /// Write the 4-byte magic number and 4-byte version/flags field.
    pub fn write(writer: *BufferWriter): void ! ExrError {
        writer.writeSlice(&MAGIC_NUMBER) catch |e| return e;
        return writer.writeU32Le(_.toVersionField());
    }
}

/// Coordinates of a single tile within a mipmap/ripmap pyramid.
pub struct TileCoordinates {
    pub tile_index: Vec2Usize,
    pub level_index: Vec2Usize,

    pub static fn new(tile_x: usize, tile_y: usize, level_x: usize, level_y: usize): TileCoordinates {
        return TileCoordinates {
            tile_index: Vec2Usize.new(tile_x, tile_y),
            level_index: Vec2Usize.new(level_x, level_y),
        };
    }

    pub fn isLargestResolutionLevel(): bool {
        return _.level_index.x == 0 && _.level_index.y == 0;
    }

    pub fn eql(other: TileCoordinates): bool {
        return _.tile_index.eql(other.tile_index) && _.level_index.eql(other.level_index);
    }
}

/// Resolution and tile coordinate descriptor for a single tiled block.
pub struct TileIndices {
    pub size: Vec2Usize,
    pub location: TileCoordinates,
}

/// Position and dimensions of a single block (scanline group or tile) within a layer.
pub struct BlockGeometry {
    pub layer_index: usize,
    pub level: Vec2Usize,
    pub pixel_position: Vec2Usize,
    pub pixel_size: Vec2Usize,
}

/// Offset tables for all parts in an OpenEXR file.
/// Each part `i` has `headers[i].chunk_count` 64-bit byte offsets from the start of the file.
pub struct OffsetTables {
    pub tables: [][]u64,

    pub static fn read(
        allocator: std.mem.Allocator,
        reader: *SliceReader,
        headers: []const Header,
    ): OffsetTables ! ExrError {
        let tables = unsafe { allocator.alloc([]u64, headers.len) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < i) : (j += 1) {
                unsafe { allocator.free(tables[j]); }
            }
            unsafe { allocator.free(tables); }
        }

        while (i < headers.len) : (i += 1) {
            const count = headers[i].chunk_count;
            tables[i] = reader.readU64SliceLe(allocator, count) catch |e| return e;
        }
        return OffsetTables { tables: tables };
    }

    pub fn write(writer: *BufferWriter): void ! ExrError {
        for (tbl of _.tables) {
            writer.writeU64SliceLe(tbl) catch |e| return e;
        }
    }

    pub fn totalChunks(): usize {
        let total: usize = 0;
        for (tbl of _.tables) {
            total += tbl.len;
        }
        return total;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (tbl of _.tables) {
            if (tbl.len > 0) unsafe { allocator.free(tbl); }
        }
        if (_.tables.len > 0) unsafe { allocator.free(_.tables); }
        _.tables = &[];
    }
}

/// Complete parsed metadata of an OpenEXR file: version requirements + all part headers.
pub struct MetaData {
    pub requirements: Requirements,
    pub headers: []Header,

    /// Create `MetaData` from an owned slice of `Header`s (takes ownership).
    pub static fn fromHeaders(headers: []Header): MetaData ! ExrError {
        const req = Requirements.fromHeaders(headers) catch |e| return e;
        return MetaData {
            requirements: req,
            headers: headers,
        };
    }

    /// Create `MetaData` for a single `Header` (allocates a 1-element header slice).
    pub static fn fromSingleHeader(allocator: std.mem.Allocator, header: Header): MetaData ! ExrError {
        let slice = unsafe { allocator.alloc(Header, 1) } catch return ExrError.OutOfMemory;
        slice[0] = header;
        return MetaData.fromHeaders(slice) catch |e| {
            unsafe { allocator.free(slice); }
            return e;
        };
    }

    /// Read `MetaData` (magic, version, and all part headers) from a byte slice.
    pub static fn readFromSlice(
        allocator: std.mem.Allocator,
        data: []const u8,
        strict: bool,
    ): MetaData ! ExrError {
        let reader = SliceReader.init(data);
        return MetaData.readFromReader(allocator, &reader, strict);
    }

    /// Read `MetaData` from a `SliceReader`, leaving the reader positioned at the start of the offset tables.
    pub static fn readFromReader(
        allocator: std.mem.Allocator,
        reader: *SliceReader,
        strict: bool,
    ): MetaData ! ExrError {
        const req = Requirements.read(reader, strict) catch |e| return e;
        const max_name_len = req.maxNameLen();

        let list = std.ArrayListUnmanaged(Header).empty;
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) : (i += 1) {
                list.items[i].deinit(allocator);
            }
            list.deinit(allocator);
        }

        if (req.is_multilayer) {
            while (true) {
                const is_end = reader.skipIfEq(0) catch |e| return e;
                if (is_end) break;
                const h = Header.read(allocator, reader, max_name_len, true, strict) catch |e| return e;
                list.append(allocator, h) catch {
                    let mut_h = h;
                    mut_h.deinit(allocator);
                    return ExrError.OutOfMemory;
                };
            }
            if (list.items.len == 0) return ExrError.InvalidHeader;
        } else {
            const h = Header.read(allocator, reader, max_name_len, false, strict) catch |e| return e;
            list.append(allocator, h) catch {
                let mut_h = h;
                mut_h.deinit(allocator);
                return ExrError.OutOfMemory;
            };
        }

        const owned = list.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
        return MetaData {
            requirements: req,
            headers: owned,
        };
    }

    /// Write magic, version/flags, and all part headers (plus multi-part terminator) to `writer`.
    pub fn writeToWriter(writer: *BufferWriter): void ! ExrError {
        const req = Requirements.fromHeaders(_.headers) catch |e| return e;
        req.write(writer) catch |e| return e;

        for (h of _.headers) {
            h.write(writer, req.is_multilayer) catch |e| return e;
        }

        if (req.is_multilayer) {
            writer.writeU8(0) catch |e| return e;
        }
    }

    /// Total number of chunks across all headers in this file.
    pub fn totalChunkCount(): usize {
        let total: usize = 0;
        for (h of _.headers) {
            total += h.chunk_count;
        }
        return total;
    }

    /// Validate all headers and cross-part consistency (e.g. unique part names in multi-part files).
    pub fn validate(strict: bool): void ! ExrError {
        if (_.headers.len == 0) return ExrError.InvalidHeader;
        const is_multi = _.headers.len > 1;
        let i: usize = 0;
        while (i < _.headers.len) : (i += 1) {
            _.headers[i].validate(is_multi, strict) catch |e| return e;
            if (is_multi && strict) {
                if (ni := _.headers[i].own_attributes.layer_name) {
                    let j: usize = 0;
                    while (j < i) : (j += 1) {
                        if (nj := _.headers[j].own_attributes.layer_name) {
                            if (ni.eql(nj)) return ExrError.InvalidHeader;
                        }
                    }
                }
            }
        }
    }

    /// Enumerate every block (scanline group or tile) across all headers in canonical order.
    pub fn enumerateBlockGeometries(allocator: std.mem.Allocator): ([]BlockGeometry) ! ExrError {
        let out = std.ArrayListUnmanaged(BlockGeometry).empty;
        errdefer out.deinit(allocator);

        let layer_idx: usize = 0;
        while (layer_idx < _.headers.len) : (layer_idx += 1) {
            const h = _.headers[layer_idx];
            switch (h.blocks) {
                .scan_lines => {
                    const lines_per_block = h.compression.scanLinesPerBlock();
                    const block_count = computeBlockCount(h.layer_size.y, lines_per_block);
                    let b: usize = 0;
                    while (b < block_count) : (b += 1) {
                        const y_idx = if (h.line_order == .decreasing) (block_count - 1 - b) else b;
                        const y_pos = y_idx * lines_per_block;
                        const block_h = calculateBlockSize(h.layer_size.y, lines_per_block, y_idx);
                        out.append(allocator, BlockGeometry {
                            layer_index: layer_idx,
                            level: Vec2Usize.zero(),
                            pixel_position: Vec2Usize.new(0, y_pos),
                            pixel_size: Vec2Usize.new(h.layer_size.x, block_h),
                        }) catch return ExrError.OutOfMemory;
                    }
                },
                .tiles => |td| {
                    const levels = collectLevelIndices(allocator, h.layer_size, td) catch |e| return e;
                    defer { unsafe { allocator.free(levels); } }
                    for (lvl of levels) {
                        const lvl_w = computeLevelSize(td.rounding_mode, h.layer_size.x, lvl.x);
                        const lvl_h = computeLevelSize(td.rounding_mode, h.layer_size.y, lvl.y);
                        const tx_count = computeBlockCount(lvl_w, td.tile_size.x);
                        const ty_count = computeBlockCount(lvl_h, td.tile_size.y);
                        let ty: usize = 0;
                        while (ty < ty_count) : (ty += 1) {
                            const y_idx = if (h.line_order == .decreasing) (ty_count - 1 - ty) else ty;
                            const y_pos = y_idx * td.tile_size.y;
                            const th = calculateBlockSize(lvl_h, td.tile_size.y, y_idx);
                            let tx: usize = 0;
                            while (tx < tx_count) : (tx += 1) {
                                const x_pos = tx * td.tile_size.x;
                                const tw = calculateBlockSize(lvl_w, td.tile_size.x, tx);
                                out.append(allocator, BlockGeometry {
                                    layer_index: layer_idx,
                                    level: lvl,
                                    pixel_position: Vec2Usize.new(x_pos, y_pos),
                                    pixel_size: Vec2Usize.new(tw, th),
                                }) catch return ExrError.OutOfMemory;
                            }
                        }
                    }
                },
            }
        }
        return out.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
    }

    pub fn clone(allocator: std.mem.Allocator): MetaData ! ExrError {
        let out = unsafe { allocator.alloc(Header, _.headers.len) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < _.headers.len) : (i += 1) {
            out[i] = _.headers[i].clone(allocator) catch |e| {
                let j: usize = 0;
                while (j < i) : (j += 1) {
                    out[j].deinit(allocator);
                }
                unsafe { allocator.free(out); }
                return e;
            };
        }
        return MetaData {
            requirements: _.requirements,
            headers: out,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.headers.len) : (i += 1) {
            _.headers[i].deinit(allocator);
        }
        if (_.headers.len > 0) unsafe { allocator.free(_.headers); }
        _.headers = &[];
    }
}

/// Number of blocks (scanline chunks or tiles along one axis) needed to cover `full_res`.
pub fn computeBlockCount(full_res: usize, tile_size: usize): usize {
    if (full_res == 0 || tile_size == 0) return 0;
    return (full_res + tile_size - 1) / tile_size;
}

/// Calculate the exact pixel extent of block `block_index` along one axis (last block may be smaller).
pub fn calculateBlockSize(full_res: usize, tile_size: usize, block_index: usize): usize {
    const start = block_index * tile_size;
    if (start >= full_res) return 0;
    return minUsize(tile_size, full_res - start);
}

/// Calculate the pixel position and size of a 2D block `(block_x, block_y)`.
pub struct BlockPositionAndSize {
    pub position: Vec2Usize,
    pub size: Vec2Usize,
}

pub fn calculateBlockPositionAndSize(
    total_size: Vec2Usize,
    block_size: Vec2Usize,
    block_index: Vec2Usize,
): BlockPositionAndSize ! ExrError {
    const pos = Vec2Usize.new(block_index.x * block_size.x, block_index.y * block_size.y);
    if (pos.x >= total_size.x || pos.y >= total_size.y) return ExrError.InvalidChunk;
    const sz = Vec2Usize.new(
        minUsize(block_size.x, total_size.x - pos.x),
        minUsize(block_size.y, total_size.y - pos.y),
    );
    return BlockPositionAndSize { position: pos, size: sz };
}

/// Number of mipmap / ripmap levels along one axis for `full_res`.
pub fn computeLevelCount(round: RoundingMode, full_res: usize): usize {
    if (full_res == 0) return 0;
    return (round.log2(full_res as u32) as usize) + 1;
}

/// Pixel dimension at `level_index` along one axis.
pub fn computeLevelSize(round: RoundingMode, full_res: usize, level_index: usize): usize {
    if (level_index == 0) return full_res;
    if (level_index >= 31) return 1;
    const shift: u5 = level_index as u5;
    const denom: usize = (@as(usize, 1) << shift);
    const sz = round.divideUsize(full_res, denom);
    return if (sz > 0) sz else 1;
}

/// Compute total chunk count for a header given its compression, resolution, and block description.
pub fn computeChunkCount(compression: Compression, data_size: Vec2Usize, blocks: BlockDescription): usize {
    switch (blocks) {
        .scan_lines => return computeBlockCount(data_size.y, compression.scanLinesPerBlock()),
        .tiles => |td| return computeTiledChunkCount(data_size, td),
    }
}

/// Collect all `(level_x, level_y)` pairs for a `TileDescription`.
pub fn collectLevelIndices(
    allocator: std.mem.Allocator,
    full_size: Vec2Usize,
    td: TileDescription,
): ([]Vec2Usize) ! ExrError {
    let out = std.ArrayListUnmanaged(Vec2Usize).empty;
    errdefer out.deinit(allocator);

    switch (td.level_mode) {
        .singular => {
            out.append(allocator, Vec2Usize.zero()) catch return ExrError.OutOfMemory;
        },
        .mip_map => {
            const max_dim = if (full_size.x > full_size.y) full_size.x else full_size.y;
            const n = computeLevelCount(td.rounding_mode, max_dim);
            let i: usize = 0;
            while (i < n) : (i += 1) {
                out.append(allocator, Vec2Usize.new(i, i)) catch return ExrError.OutOfMemory;
            }
        },
        .rip_map => {
            const nx = computeLevelCount(td.rounding_mode, full_size.x);
            const ny = computeLevelCount(td.rounding_mode, full_size.y);
            let ly: usize = 0;
            while (ly < ny) : (ly += 1) {
                let lx: usize = 0;
                while (lx < nx) : (lx += 1) {
                    out.append(allocator, Vec2Usize.new(lx, ly)) catch return ExrError.OutOfMemory;
                }
            }
        },
    }
    return out.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
}
