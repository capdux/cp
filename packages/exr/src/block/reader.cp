// OpenEXR low-level chunk & block reader with offset-table seeking, filtering, and progress callbacks.
// Ported from crates.io/exr@1.74.3 `src/block/reader.rs`.

const std = @import("std");
import { ExrError, u64ToUsize } from "../error.cp";
import { SliceReader } from "../io.cp";
import { MetaData, OffsetTables } from "../meta/mod.cp";
import { Chunk } from "./chunk.cp";
import { UncompressedBlock } from "./mod.cp";

/// Callback signature invoked after each chunk is read (`progress` in `0.0..=1.0`).
/// Return `ExrError.Aborted` to cancel reading early.
pub type ProgressCallback = *const fn (f64) ExrError!void;

/// Predicate deciding whether a chunk belonging to `layer_index` should be read and decompressed.
pub type LayerFilter = *const fn (usize) bool;

/// Low-level OpenEXR reader positioned over an in-memory file buffer.
/// Parses `MetaData` and `OffsetTables`, then yields raw `Chunk`s or decompressed `UncompressedBlock`s.
pub struct BlockReader {
    pub allocator: std.mem.Allocator,
    pub reader: SliceReader,
    pub meta_data: MetaData,
    pub offset_tables: OffsetTables,
    pub pedantic: bool,
    pub current_layer: usize,
    pub current_chunk_in_layer: usize,
    pub chunks_read: usize,
    pub total_chunks: usize,

    /// Initialize a `BlockReader` by parsing the OpenEXR header and offset tables from `data`.
    pub static fn fromSlice(
        allocator: std.mem.Allocator,
        data: []const u8,
        pedantic: bool,
    ): BlockReader ! ExrError {
        let reader = SliceReader.init(data);
        let meta = MetaData.readFromReader(allocator, &reader, pedantic) catch |e| return e;
        errdefer meta.deinit(allocator);

        let offsets = OffsetTables.read(allocator, &reader, meta.headers) catch |e| return e;
        errdefer offsets.deinit(allocator);

        const total = offsets.totalChunks();

        return BlockReader {
            allocator: allocator,
            reader: reader,
            meta_data: meta,
            offset_tables: offsets,
            pedantic: pedantic,
            current_layer: 0,
            current_chunk_in_layer: 0,
            chunks_read: 0,
            total_chunks: total,
        };
    }

    /// Return the parsed `MetaData`.
    pub fn metaData(): MetaData {
        return _.meta_data;
    }

    /// Total number of chunks across all layers in the file.
    pub fn expectedChunkCount(): usize {
        return _.total_chunks;
    }

    /// Number of chunks remaining to be read.
    pub fn remainingChunks(): usize {
        if (_.chunks_read >= _.total_chunks) return 0;
        return _.total_chunks - _.chunks_read;
    }

    /// Read the next `Chunk` using the offset tables (returns `null` when all chunks have been read).
    pub fn nextChunk(*_): (Chunk?) ! ExrError {
        while (_.current_layer < _.offset_tables.tables.len) {
            const tbl = _.offset_tables.tables[_.current_layer];
            if (_.current_chunk_in_layer < tbl.len) {
                const offset_u64 = tbl[_.current_chunk_in_layer];
                _.current_chunk_in_layer += 1;
                _.chunks_read += 1;

                const offset = u64ToUsize(offset_u64) catch return ExrError.InvalidChunk;
                _.reader.seekTo(offset) catch return ExrError.InvalidChunk;
                const chunk = Chunk.read(_.allocator, &_.reader, _.meta_data) catch |e| return e;
                return chunk;
            }
            _.current_layer += 1;
            _.current_chunk_in_layer = 0;
        }
        return null;
    }

    /// Read and decompress the next `UncompressedBlock` (returns `null` at EOF).
    pub fn nextBlock(*_): (UncompressedBlock?) ! ExrError {
        const maybe_chunk = _.nextChunk() catch |e| return e;
        if (c := maybe_chunk) {
            let chunk = c;
            defer chunk.deinit(_.allocator);
            const block = UncompressedBlock.decompressChunk(
                _.allocator,
                chunk,
                _.meta_data,
                _.pedantic,
            ) catch |e| return e;
            return block;
        }
        return null;
    }

    /// Read all chunks belonging to a specific `layer_index` and decompress them into blocks.
    pub fn readAllBlocksForLayer(*_, layer_index: usize): ([]UncompressedBlock) ! ExrError {
        if (layer_index >= _.offset_tables.tables.len) return ExrError.InvalidChunk;
        const tbl = _.offset_tables.tables[layer_index];

        let blocks = std.ArrayListUnmanaged(UncompressedBlock).empty;
        errdefer {
            let i: usize = 0;
            while (i < blocks.items.len) : (i += 1) {
                blocks.items[i].deinit(_.allocator);
            }
            blocks.deinit(_.allocator);
        }
        blocks.ensureTotalCapacity(_.allocator, tbl.len) catch return ExrError.OutOfMemory;

        for (offset_u64 of tbl) {
            const offset = u64ToUsize(offset_u64) catch return ExrError.InvalidChunk;
            _.reader.seekTo(offset) catch return ExrError.InvalidChunk;
            let chunk = Chunk.read(_.allocator, &_.reader, _.meta_data) catch |e| return e;
            defer chunk.deinit(_.allocator);

            const block = UncompressedBlock.decompressChunk(
                _.allocator,
                chunk,
                _.meta_data,
                _.pedantic,
            ) catch |e| return e;
            blocks.appendAssumeCapacity(block);
        }

        return blocks.toOwnedSlice(_.allocator) catch return ExrError.OutOfMemory;
    }

    /// Read and decompress every block across all layers in the file.
    pub fn readAllBlocks(*_, on_progress: ProgressCallback?): ([]UncompressedBlock) ! ExrError {
        let blocks = std.ArrayListUnmanaged(UncompressedBlock).empty;
        errdefer {
            let i: usize = 0;
            while (i < blocks.items.len) : (i += 1) {
                blocks.items[i].deinit(_.allocator);
            }
            blocks.deinit(_.allocator);
        }
        blocks.ensureTotalCapacity(_.allocator, _.total_chunks) catch return ExrError.OutOfMemory;

        while (true) {
            const maybe_block = _.nextBlock() catch |e| return e;
            if (b := maybe_block) {
                blocks.appendAssumeCapacity(b);
                if (cb := on_progress) {
                    const pct: f64 = if (_.total_chunks > 0)
                        (_.chunks_read as f64) / (_.total_chunks as f64)
                    else
                        1.0;
                    cb(pct) catch |e| return e;
                }
            } else {
                break;
            }
        }

        return blocks.toOwnedSlice(_.allocator) catch return ExrError.OutOfMemory;
    }

    /// Reset iteration cursors to re-read chunks from the start.
    pub fn reset(*_) {
        _.current_layer = 0;
        _.current_chunk_in_layer = 0;
        _.chunks_read = 0;
    }

    /// Validate that all offset table entries lie within the file bounds and are strictly ordered
    /// when `strict == true`.
    pub fn validateOffsets(strict: bool): void ! ExrError {
        const total_len = _.reader.totalLen() as u64;
        for (tbl of _.offset_tables.tables) {
            let prev: u64 = 0;
            for (off of tbl) {
                if (off >= total_len) return ExrError.InvalidChunk;
                if (strict && off <= prev) return ExrError.InvalidChunk;
                prev = off;
            }
        }
    }

    pub fn deinit(*_) {
        _.offset_tables.deinit(_.allocator);
        _.meta_data.deinit(_.allocator);
    }
}
