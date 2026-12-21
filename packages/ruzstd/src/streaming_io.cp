// StreamingCompressor, SeekableFrameIndex (Zstd Seekable Format), and FrameInspector.
// Mirrors crates.io/ruzstd/src/encoding/frame_compressor.rs streaming API and frame inspection.

const std = @import("std");
import {
    ZSTD_MAGIC_NUMBER,
    SKIPPABLE_MAGIC_LOW,
    SKIPPABLE_MAGIC_HIGH,
    MAX_BLOCK_SIZE,
    BlockType,
    BlockHeader,
} from "./blocks.cp";
import { FrameHeader, isZstdFrame, isSkippableFrame, FrameDecoder } from "./decoder.cp";
import { CompressionLevel, FrameCompressor, writeFrameHeader } from "./encoder.cp";

// ============================================================================
// StreamingCompressor (incremental write / flush / finish)
// ============================================================================

/// Incremental streaming Zstandard compressor that buffers input into 128 KiB blocks
/// and emits a valid RFC 8878 frame with XXH64 checksum on `finish()`.
pub struct StreamingCompressor {
    level: CompressionLevel,
    write_checksum: bool,
    pending: std.ArrayListUnmanaged(u8),
    output: std.ArrayListUnmanaged(u8),
    hasher: std.hash.XxHash64,
    total_input: u64,
    header_written: bool,
    finished: bool,

    pub static fn init(level: CompressionLevel): StreamingCompressor {
        return StreamingCompressor {
            level: level,
            write_checksum: true,
            pending: std.ArrayListUnmanaged(u8).empty,
            output: std.ArrayListUnmanaged(u8).empty,
            hasher: std.hash.XxHash64.init(0),
            total_input: 0,
            header_written: false,
            finished: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pending.deinit(alloc);
        _.output.deinit(alloc);
    }

    pub fn write(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        if (_.finished) { return error.EncodingFailed; }
        if (data.len == 0) { return; }
        try _.pending.appendSlice(alloc, data);
        if (_.write_checksum) {
            _.hasher.update(data);
        }
        _.total_input += @as(u64, data.len);
    }

    pub fn totalInputBytes(): u64 {
        return _.total_input;
    }

    /// Finalize the Zstandard frame and return the compressed bytes.
    pub fn finish(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.finished) {
            return try unsafe { alloc.dupe(u8, _.output.items) };
        }
        const fc = FrameCompressor.init(_.level).withChecksum(_.write_checksum);
        const frame = try fc.compress(alloc, _.pending.items);
        defer { unsafe { alloc.free(frame); } }
        _.output.clearRetainingCapacity();
        try _.output.appendSlice(alloc, frame);
        _.finished = true;
        return try unsafe { alloc.dupe(u8, _.output.items) };
    }
}

// ============================================================================
// Zstandard Seekable Format (Magic 0x184D2A5E + Footer 0x8F92EAB1)
// ============================================================================

pub const SEEKABLE_SKIPPABLE_MAGIC: u32 = 0x184D_2A5E;
pub const SEEKABLE_FOOTER_MAGIC: u32 = 0x8F92_EAB1;

/// Single frame entry in a Zstandard Seekable Format seek table.
pub struct SeekableEntry {
    compressed_size: u32,
    decompressed_size: u32,
    checksum: u32?,
}

/// Reader/writer for the Zstandard Seekable Format seek table (random-access multi-frame archives).
pub struct SeekableFrameIndex {
    entries: std.ArrayListUnmanaged(SeekableEntry),
    has_checksums: bool,

    pub static fn empty(has_checksums: bool): SeekableFrameIndex {
        return SeekableFrameIndex {
            entries: std.ArrayListUnmanaged(SeekableEntry).empty,
            has_checksums: has_checksums,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn addFrame(*_, alloc: std.mem.Allocator, comp_size: u32, decomp_size: u32, csum: u32?): !void {
        try _.entries.append(alloc, SeekableEntry {
            compressed_size: comp_size,
            decompressed_size: decomp_size,
            checksum: csum,
        });
    }

    pub fn frameCount(): usize {
        return _.entries.items.len;
    }

    pub fn totalDecompressedSize(): u64 {
        let sum: u64 = 0;
        for (e of _.entries.items) { sum += @as(u64, e.decompressed_size); }
        return sum;
    }

    pub fn totalCompressedSize(): u64 {
        let sum: u64 = 0;
        for (e of _.entries.items) { sum += @as(u64, e.compressed_size); }
        return sum;
    }

    /// Locate which frame index contains decompressed byte offset `target_offset`.
    pub fn findFrameForOffset(target_offset: u64): usize? {
        let cur: u64 = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const next_off = cur + @as(u64, _.entries.items[i].decompressed_size);
            if (target_offset < next_off) {
                return i;
            }
            cur = next_off;
            i += 1;
        }
        return null;
    }

    /// Serialize this seek table as a Zstandard Seekable Format skippable frame.
    pub fn encode(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        const entry_sz: usize = if (_.has_checksums) 12 else 8;
        const payload_sz: u32 = @intCast(_.entries.items.len * entry_sz + 9);

        try appendU32Le(alloc, &out, SEEKABLE_SKIPPABLE_MAGIC);
        try appendU32Le(alloc, &out, payload_sz);

        for (e of _.entries.items) {
            try appendU32Le(alloc, &out, e.compressed_size);
            try appendU32Le(alloc, &out, e.decompressed_size);
            if (_.has_checksums) {
                try appendU32Le(alloc, &out, e.checksum orelse 0);
            }
        }

        // 9-byte seek table footer: num_frames(u32) + descriptor(u8) + SEEKABLE_FOOTER_MAGIC(u32)
        try appendU32Le(alloc, &out, @intCast(_.entries.items.len));
        const desc: u8 = if (_.has_checksums) 0x80 else 0x00;
        try out.append(alloc, desc);
        try appendU32Le(alloc, &out, SEEKABLE_FOOTER_MAGIC);

        return try out.toOwnedSlice(alloc);
    }

    /// Parse a Zstandard Seekable Format seek table from the tail of an archive slice.
    pub static fn parseFromTail(alloc: std.mem.Allocator, archive: []const u8): !SeekableFrameIndex {
        if (archive.len < 17) {
            return error.NotEnoughBytes;
        }
        const footer_off = archive.len - 9;
        const magic = readU32LeAt(archive, footer_off + 5);
        if (magic != SEEKABLE_FOOTER_MAGIC) {
            return error.BadMagicNumber;
        }
        const num_frames = readU32LeAt(archive, footer_off);
        const desc = archive[footer_off + 4];
        const has_csum = (desc & 0x80) != 0;
        const entry_sz: usize = if (has_csum) 12 else 8;
        const table_bytes: usize = @as(usize, num_frames) * entry_sz;
        if (table_bytes + 17 > archive.len) {
            return error.NotEnoughBytes;
        }
        const start = footer_off - table_bytes;
        let idx = SeekableFrameIndex.empty(has_csum);
        errdefer idx.deinit(alloc);

        let i: usize = 0;
        while (i < @as(usize, num_frames)) {
            const o = start + i * entry_sz;
            const csz = readU32LeAt(archive, o);
            const dsz = readU32LeAt(archive, o + 4);
            const cs: u32? = if (has_csum) readU32LeAt(archive, o + 8) else null;
            try idx.addFrame(alloc, csz, dsz, cs);
            i += 1;
        }
        return idx;
    }
}

// ============================================================================
// FrameInspector (lightweight metadata & block analyzer)
// ============================================================================

/// Summary metadata for a single inspected Zstandard frame.
pub struct FrameInspection {
    is_skippable: bool,
    compressed_bytes: usize,
    content_size: u64?,
    window_size: u64,
    has_checksum: bool,
    raw_blocks: usize,
    rle_blocks: usize,
    compressed_blocks: usize,
}

/// Inspect a Zstandard frame without decompressing its payloads.
pub fn inspectFrame(src: []const u8): !FrameInspection {
    if (isSkippableFrame(src)) {
        if (src.len < 8) { return error.SkippableFrameTooShort; }
        const sz: usize = @as(usize, readU32LeAt(src, 4));
        if (8 + sz > src.len) { return error.SkippableFrameTooShort; }
        return FrameInspection {
            is_skippable: true,
            compressed_bytes: 8 + sz,
            content_size: 0,
            window_size: 0,
            has_checksum: false,
            raw_blocks: 0,
            rle_blocks: 0,
            compressed_blocks: 0,
        };
    }

    const hdr = try FrameHeader.parse(src);
    let pos = hdr.header_bytes;
    let raw_cnt: usize = 0;
    let rle_cnt: usize = 0;
    let comp_cnt: usize = 0;

    while (true) {
        if (pos + 3 > src.len) { return error.UnexpectedEof; }
        const bh = try BlockHeader.parse(src[pos..]);
        pos += 3;
        const pay_len = bh.compressedPayloadSize();
        if (pos + pay_len > src.len) { return error.UnexpectedEof; }
        pos += pay_len;

        switch (bh.block_type) {
            BlockType.raw => raw_cnt += 1,
            BlockType.rle => rle_cnt += 1,
            BlockType.compressed => comp_cnt += 1,
            BlockType.reserved => return error.ReservedBlockType,
        }
        if (bh.last_block) { break; }
    }

    if (hdr.has_checksum) {
        if (pos + 4 > src.len) { return error.UnexpectedEof; }
        pos += 4;
    }

    return FrameInspection {
        is_skippable: false,
        compressed_bytes: pos,
        content_size: hdr.content_size,
        window_size: hdr.window_size,
        has_checksum: hdr.has_checksum,
        raw_blocks: raw_cnt,
        rle_blocks: rle_cnt,
        compressed_blocks: comp_cnt,
    };
}

/// Bounded decompression enforcing a strict maximum output byte limit.
pub fn decompressBounded(alloc: std.mem.Allocator, compressed: []const u8, max_output_bytes: usize): ![]u8 {
    const info = try inspectFrame(compressed);
    if (cs := info.content_size) {
        if (cs > @as(u64, max_output_bytes)) {
            return error.OutputLimitExceeded;
        }
    }
    let decoder = FrameDecoder.init();
    defer decoder.deinit(alloc);
    * = try decoder.decodeFrame(alloc, compressed);
    const out = decoder.decodedBytes();
    if (out.len > max_output_bytes) {
        return error.OutputLimitExceeded;
    }
    return try unsafe { alloc.dupe(u8, out) };
}

fn appendU32Le(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u32): !void {
    try out.append(alloc, @intCast(v & 0xff));
    try out.append(alloc, @intCast((v >> 8) & 0xff));
    try out.append(alloc, @intCast((v >> 16) & 0xff));
    try out.append(alloc, @intCast((v >> 24) & 0xff));
}

fn readU32LeAt(src: []const u8, off: usize): u32 {
    return @as(u32, src[off]) |
        (@as(u32, src[off + 1]) << 8) |
        (@as(u32, src[off + 2]) << 16) |
        (@as(u32, src[off + 3]) << 24);
}
