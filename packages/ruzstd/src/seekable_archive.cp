// Zstandard Seekable Archive Writer & Random-Access Reader.
// Implements the official Zstandard Seekable Format specification on top of FrameCompressor/FrameDecoder.

const std = @import("std");
import { CompressionLevel, FrameCompressor } from "./encoder.cp";
import { FrameDecoder } from "./decoder.cp";
import { SeekableFrameIndex } from "./streaming_io.cp";

/// Builds a multi-frame Zstandard Seekable Archive supporting O(log N) random-access reads.
pub struct SeekableArchiveWriter {
    frame_size: usize,
    level: CompressionLevel,
    write_checksums: bool,
    buf: std.ArrayListUnmanaged(u8),
    index: SeekableFrameIndex,
    pending: std.ArrayListUnmanaged(u8),

    pub static fn init(frame_size: usize, level: CompressionLevel, write_checksums: bool): SeekableArchiveWriter {
        const fsz = if (frame_size < 1024) 1024 else frame_size;
        return SeekableArchiveWriter {
            frame_size: fsz,
            level: level,
            write_checksums: write_checksums,
            buf: std.ArrayListUnmanaged(u8).empty,
            index: SeekableFrameIndex.empty(write_checksums),
            pending: std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
        _.index.deinit(alloc);
        _.pending.deinit(alloc);
    }

    /// Append uncompressed bytes, automatically flushing complete frames of `frame_size`.
    pub fn write(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        let pos: usize = 0;
        while (pos < data.len) {
            const room = _.frame_size - _.pending.items.len;
            const take = if (data.len - pos < room) data.len - pos else room;
            try _.pending.appendSlice(alloc, data[pos..pos + take]);
            pos += take;
            if (_.pending.items.len >= _.frame_size) {
                try _.flushFrame(alloc);
            }
        }
    }

    /// Flush the current pending bytes as an independent Zstandard frame.
    pub fn flushFrame(*_, alloc: std.mem.Allocator): !void {
        if (_.pending.items.len == 0) {
            return;
        }
        const fc = FrameCompressor.init(_.level).withChecksum(_.write_checksums);
        const compressed = try fc.compress(alloc, _.pending.items);
        defer alloc.free(compressed);

        const csum: u32? = if (_.write_checksums) @as(u32, @truncate(std.hash.XxHash64.hash(0, _.pending.items))) else null;
        try _.index.addFrame(alloc, @intCast(compressed.len), @intCast(_.pending.items.len), csum);
        try _.buf.appendSlice(alloc, compressed);
        _.pending.clearRetainingCapacity();
    }

    /// Finalize the archive by flushing any remaining data and appending the seek table skippable frame.
    pub fn finish(*_, alloc: std.mem.Allocator): ![]u8 {
        try _.flushFrame(alloc);
        const table = try _.index.encode(alloc);
        defer alloc.free(table);
        try _.buf.appendSlice(alloc, table);
        return try alloc.dupe(u8, _.buf.items);
    }

    pub fn frameCount(): usize {
        return _.index.frameCount();
    }
}

/// Random-access reader for Zstandard Seekable Archives.
/// Parses the tail seek table and decompresses ONLY the frames overlapping a requested byte range.
pub struct SeekableArchiveReader {
    archive: []const u8,
    index: SeekableFrameIndex,
    comp_offsets: std.ArrayListUnmanaged(u64),
    decomp_offsets: std.ArrayListUnmanaged(u64),

    pub static fn open(alloc: std.mem.Allocator, archive: []const u8): !SeekableArchiveReader {
        let idx = try SeekableFrameIndex.parseFromTail(alloc, archive);
        errdefer idx.deinit(alloc);

        let c_offs = std.ArrayListUnmanaged(u64).empty;
        errdefer c_offs.deinit(alloc);
        let d_offs = std.ArrayListUnmanaged(u64).empty;
        errdefer d_offs.deinit(alloc);

        let c_acc: u64 = 0;
        let d_acc: u64 = 0;
        for (e of idx.entries.items) {
            try c_offs.append(alloc, c_acc);
            try d_offs.append(alloc, d_acc);
            c_acc += @as(u64, e.compressed_size);
            d_acc += @as(u64, e.decompressed_size);
        }

        return SeekableArchiveReader {
            archive: archive,
            index: idx,
            comp_offsets: c_offs,
            decomp_offsets: d_offs,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.index.deinit(alloc);
        _.comp_offsets.deinit(alloc);
        _.decomp_offsets.deinit(alloc);
    }

    pub fn frameCount(): usize {
        return _.index.frameCount();
    }

    pub fn totalDecompressedSize(): u64 {
        return _.index.totalDecompressedSize();
    }

    /// Decompress a single frame by index.
    pub fn readFrame(alloc: std.mem.Allocator, frame_idx: usize): ![]u8 {
        if (frame_idx >= _.index.entries.items.len) {
            return error.UnexpectedEof;
        }
        const entry = _.index.entries.items[frame_idx];
        const c_start: usize = @intCast(_.comp_offsets.items[frame_idx]);
        const c_end: usize = c_start + @as(usize, entry.compressed_size);
        if (c_end > _.archive.len) {
            return error.UnexpectedEof;
        }

        let decoder = FrameDecoder.init();
        defer decoder.deinit(alloc);
        * = try decoder.decodeFrame(alloc, _.archive[c_start..c_end]);
        const raw = decoder.decodedBytes();

        if (expected_csum := entry.checksum) {
            const actual_csum: u32 = @truncate(std.hash.XxHash64.hash(0, raw));
            if (actual_csum != expected_csum) {
                return error.ChecksumMismatch;
            }
        }
        return try alloc.dupe(u8, raw);
    }

    /// Random-access range read: decompress only the frames covering `[offset, offset + len)`.
    pub fn readRange(alloc: std.mem.Allocator, offset: u64, len: usize): ![]u8 {
        const total = _.totalDecompressedSize();
        if (offset >= total or len == 0) {
            return try alloc.dupe(u8, "");
        }
        const clamped_len: usize = if (offset + @as(u64, len) > total) @intCast(total - offset) else len;

        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        let cur_off = offset;
        let remaining = clamped_len;

        while (remaining > 0) {
            const fidx = _.index.findFrameForOffset(cur_off) orelse break;
            const frame_start = _.decomp_offsets.items[fidx];
            const frame_data = try _.readFrame(alloc, fidx);
            defer alloc.free(frame_data);

            const in_frame_off: usize = @intCast(cur_off - frame_start);
            if (in_frame_off >= frame_data.len) { break; }
            const avail = frame_data.len - in_frame_off;
            const take = if (remaining < avail) remaining else avail;
            try out.appendSlice(alloc, frame_data[in_frame_off..in_frame_off + take]);

            cur_off += @as(u64, take);
            remaining -= take;
        }
        return try out.toOwnedSlice(alloc);
    }
}
