// OpenEXR low-level chunk & block writer with automatic offset-table patching.
// Ported from crates.io/exr@1.74.3 `src/block/writer.rs`.

const std = @import("std");
import { ExrError } from "../error.cp";
import { BufferWriter } from "../io.cp";
import { MetaData } from "../meta/mod.cp";
import { Header } from "../meta/header.cp";
import { Chunk } from "./chunk.cp";
import { UncompressedBlock } from "./mod.cp";

/// Low-level OpenEXR writer that writes headers, reserves offset tables, streams compressed chunks,
/// and patches all 64-bit chunk offsets upon completion.
pub struct BlockWriter {
    pub allocator: std.mem.Allocator,
    pub writer: BufferWriter,
    pub headers: []const Header,
    pub is_multilayer: bool,
    pub offset_table_starts: []usize,
    pub written_per_layer: []usize,
    pub total_expected_chunks: usize,
    pub total_written_chunks: usize,

    /// Begin writing an OpenEXR file for `meta_data`: writes magic, version, all headers,
    /// and reserves zero-filled offset tables.
    pub static fn init(
        allocator: std.mem.Allocator,
        meta_data: MetaData,
        strict: bool,
    ): BlockWriter ! ExrError {
        meta_data.validate(strict) catch |e| return e;

        let writer = BufferWriter.init(allocator);
        errdefer writer.deinit();

        meta_data.writeToWriter(&writer) catch |e| return e;

        let starts = unsafe { allocator.alloc(usize, meta_data.headers.len) } catch return ExrError.OutOfMemory;
        errdefer { unsafe { allocator.free(starts); } }

        let counts = unsafe { allocator.alloc(usize, meta_data.headers.len) } catch return ExrError.OutOfMemory;
        errdefer { unsafe { allocator.free(counts); } }
        @memset(counts, 0);

        let total_chunks: usize = 0;
        let i: usize = 0;
        while (i < meta_data.headers.len) : (i += 1) {
            starts[i] = writer.bytePosition();
            const cc = meta_data.headers[i].computeChunkCount();
            writer.writeZeros(cc * 8) catch |e| return e;
            total_chunks += cc;
        }

        return BlockWriter {
            allocator: allocator,
            writer: writer,
            headers: meta_data.headers,
            is_multilayer: meta_data.headers.len > 1,
            offset_table_starts: starts,
            written_per_layer: counts,
            total_expected_chunks: total_chunks,
            total_written_chunks: 0,
        };
    }

    /// Write a pre-compressed `Chunk` and patch its offset into the corresponding layer's offset table.
    pub fn writeChunk(*_, chunk: Chunk): void ! ExrError {
        if (chunk.layer_index >= _.headers.len) return ExrError.InvalidChunk;
        const expected = _.headers[chunk.layer_index].computeChunkCount();
        const slot = _.written_per_layer[chunk.layer_index];
        if (slot >= expected) return ExrError.InvalidChunk;

        const chunk_offset = _.writer.bytePosition() as u64;
        const table_pos = _.offset_table_starts[chunk.layer_index] + slot * 8;
        _.writer.patchU64LeAt(table_pos, chunk_offset) catch |e| return e;

        chunk.write(&_.writer, _.is_multilayer) catch |e| return e;
        _.written_per_layer[chunk.layer_index] += 1;
        _.total_written_chunks += 1;
    }

    /// Compress an `UncompressedBlock` and write it as a `Chunk`.
    pub fn writeBlock(*_, block: UncompressedBlock): void ! ExrError {
        let chunk = block.compressToChunk(_.allocator, _.headers) catch |e| return e;
        defer chunk.deinit(_.allocator);
        return _.writeChunk(chunk);
    }

    /// Write an entire slice of `UncompressedBlock`s in order.
    pub fn writeBlocks(*_, blocks: []const UncompressedBlock): void ! ExrError {
        for (b of blocks) {
            _.writeBlock(b) catch |e| return e;
        }
    }

    /// Verify that all expected chunks were written and return the finished OpenEXR byte buffer.
    pub fn finish(*_): ([]u8) ! ExrError {
        if (_.total_written_chunks != _.total_expected_chunks) {
            return ExrError.InvalidChunk;
        }
        const owned = _.writer.toOwnedSlice() catch |e| return e;
        _.freeTables();
        return owned;
    }

    fn freeTables(*_) {
        if (_.offset_table_starts.len > 0) unsafe { _.allocator.free(_.offset_table_starts); }
        if (_.written_per_layer.len > 0) unsafe { _.allocator.free(_.written_per_layer); }
        _.offset_table_starts = &[];
        _.written_per_layer = &[];
    }

    pub fn deinit(*_) {
        _.writer.deinit();
        _.freeTables();
    }
}
