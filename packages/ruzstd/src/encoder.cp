// RFC 8878 Zstandard FrameCompressor, LZ77 MatchGenerator, and Compressed/RLE/Raw block encoder.
// Mirrors crates.io/ruzstd/src/encoding/{frame_compressor,frame_header,block_header,match_generator,blocks/compressed,levels/fastest}.rs.

const std = @import("std");
import { BitWriter } from "./bit_io.cp";
import {
    ZSTD_MAGIC_NUMBER,
    MAX_BLOCK_SIZE,
    BlockType,
    BlockHeader,
    LiteralsBlockType,
    LiteralsSectionHeader,
    SymbolCompressionMode,
    SequencesHeader,
    Sequence,
    LL_BASELINES,
    LL_EXTRA_BITS,
    ML_BASELINES,
    ML_EXTRA_BITS,
    llToCode,
    mlToCode,
    ofToCode,
} from "./blocks.cp";
import {
    FseEncodeTable,
    PREDEFINED_LL_DIST,
    PREDEFINED_LL_ACCURACY_LOG,
    PREDEFINED_ML_DIST,
    PREDEFINED_ML_ACCURACY_LOG,
    PREDEFINED_OF_DIST,
    PREDEFINED_OF_ACCURACY_LOG,
} from "./fse.cp";

// ============================================================================
// Compression Level
// ============================================================================

/// Compression effort level (mirrors `ruzstd::encoding::CompressionLevel`).
pub enum CompressionLevel: u8 {
    uncompressed = 0,
    fastest = 1,
    fast = 2,
    default_level = 3,
    better = 4,
    best = 5,

    pub fn hashLog(): u5 {
        return switch (_) {
            CompressionLevel.uncompressed => 10,
            CompressionLevel.fastest => 12,
            CompressionLevel.fast => 13,
            CompressionLevel.default_level => 14,
            CompressionLevel.better => 15,
            CompressionLevel.best => 15,
        };
    }

    pub fn minMatchLen(): usize {
        return switch (_) {
            CompressionLevel.uncompressed => 4,
            CompressionLevel.fastest => 4,
            CompressionLevel.fast => 4,
            CompressionLevel.default_level => 4,
            CompressionLevel.better => 3,
            CompressionLevel.best => 3,
        };
    }
}

// ============================================================================
// Frame Header Writer (RFC 8878 Section 3.1.1.1)
// ============================================================================

/// Write an RFC 8878 Frame Header into `out`.
pub fn writeFrameHeader(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    content_size: u64?,
    window_size: u64,
    dict_id: u32?,
    write_checksum: bool,
): !void {
    // 4-byte little-endian magic number
    try out.append(alloc, @intCast(ZSTD_MAGIC_NUMBER & 0xff));
    try out.append(alloc, @intCast((ZSTD_MAGIC_NUMBER >> 8) & 0xff));
    try out.append(alloc, @intCast((ZSTD_MAGIC_NUMBER >> 16) & 0xff));
    try out.append(alloc, @intCast((ZSTD_MAGIC_NUMBER >> 24) & 0xff));

    let fhd: u8 = 0;
    if (write_checksum) {
        fhd |= 0x04;
    }

    let dict_flag: u8 = 0;
    if (did := dict_id) {
        if (did <= 0xff) { dict_flag = 1; }
        else if (did <= 0xffff) { dict_flag = 2; }
        else { dict_flag = 3; }
    }
    fhd |= dict_flag;

    let single_segment = false;
    let fcs_flag: u8 = 0;
    if (cs := content_size) {
        if (cs < 256) {
            single_segment = true;
            fcs_flag = 0;
        } else if (cs < 65536 + 256) {
            fcs_flag = 1;
        } else if (cs <= 0xffff_ffff) {
            fcs_flag = 2;
        } else {
            fcs_flag = 3;
        }
    }
    if (single_segment) {
        fhd |= 0x20;
    }
    fhd |= (fcs_flag << 6);

    try out.append(alloc, fhd);

    // Window descriptor (omitted when single_segment is set)
    if (!single_segment) {
        const wd = encodeWindowDescriptor(window_size);
        try out.append(alloc, wd);
    }

    // Dictionary ID
    if (did := dict_id) {
        switch (dict_flag) {
            1 => try out.append(alloc, @intCast(did & 0xff)),
            2 => {
                try out.append(alloc, @intCast(did & 0xff));
                try out.append(alloc, @intCast((did >> 8) & 0xff));
            },
            3 => {
                try out.append(alloc, @intCast(did & 0xff));
                try out.append(alloc, @intCast((did >> 8) & 0xff));
                try out.append(alloc, @intCast((did >> 16) & 0xff));
                try out.append(alloc, @intCast((did >> 24) & 0xff));
            },
            else => {},
        }
    }

    // Frame Content Size
    if (cs := content_size) {
        switch (fcs_flag) {
            0 => try out.append(alloc, @intCast(cs & 0xff)),
            1 => {
                const adj: u16 = @intCast(cs - 256);
                try out.append(alloc, @intCast(adj & 0xff));
                try out.append(alloc, @intCast((adj >> 8) & 0xff));
            },
            2 => {
                const v: u32 = @intCast(cs);
                try out.append(alloc, @intCast(v & 0xff));
                try out.append(alloc, @intCast((v >> 8) & 0xff));
                try out.append(alloc, @intCast((v >> 16) & 0xff));
                try out.append(alloc, @intCast((v >> 24) & 0xff));
            },
            3 => {
                let b_idx: u6 = 0;
                while (b_idx < 8) {
                    try out.append(alloc, @intCast((cs >> (b_idx * 8)) & 0xff));
                    b_idx += 1;
                }
            },
            else => {},
        }
    }
}

fn encodeWindowDescriptor(window_size: u64): u8 {
    let target = if (window_size < 1024) 1024 else window_size;
    let exp: u8 = 0;
    while (exp < 31 and (@as(u64, 1) << @as(u6, @intCast(10 + exp + 1))) <= target) {
        exp += 1;
    }
    const base: u64 = @as(u64, 1) << @as(u6, @intCast(10 + exp));
    const step: u64 = base / 8;
    let mant: u8 = 0;
    while (mant < 7 and base + @as(u64, mant) * step < target) {
        mant += 1;
    }
    if (base + @as(u64, mant) * step < target and exp < 31) {
        exp += 1;
        mant = 0;
    }
    return (exp << 3) | (mant & 7);
}

// ============================================================================
// LZ77 Match Generator (Hash Table + Repeat Offsets)
// ============================================================================

/// Result of LZ77 matching over a single block: concatenated literals + sequence list.
pub struct BlockMatchResult {
    literals: std.ArrayListUnmanaged(u8),
    sequences: std.ArrayListUnmanaged(Sequence),

    pub static fn empty(): BlockMatchResult {
        return BlockMatchResult {
            literals: std.ArrayListUnmanaged(u8).empty,
            sequences: std.ArrayListUnmanaged(Sequence).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.literals.deinit(alloc);
        _.sequences.deinit(alloc);
    }
}

fn hash4(data: []const u8, pos: usize, shift: u5): usize {
    const v: u32 = @as(u32, data[pos]) |
        (@as(u32, data[pos + 1]) << 8) |
        (@as(u32, data[pos + 2]) << 16) |
        (@as(u32, data[pos + 3]) << 24);
    const h: u32 = v *% 2654435761;
    return @intCast(h >> shift);
}

/// Find LZ77 matches within `block` using a fast 4-byte hash table, encoding RFC 8878 repeat offsets.
pub fn generateMatches(
    alloc: std.mem.Allocator,
    block: []const u8,
    level: CompressionLevel,
    repeat_offsets: *[3]u32,
): !BlockMatchResult {
    let res = BlockMatchResult.empty();
    errdefer res.deinit(alloc);

    if (block.len < 8) {
        try res.literals.appendSlice(alloc, block);
        return res;
    }

    const hlog: u5 = level.hashLog();
    const hshift: u5 = @intCast(32 - @as(u6, hlog));
    const table_len: usize = @as(usize, 1) << hlog;
    let hash_table = try alloc.alloc(u32, table_len);
    defer alloc.free(hash_table);
    @memset(hash_table, 0xffff_ffff);

    let anchor: usize = 0;
    let pos: usize = 0;
    const limit: usize = block.len - 4;

    while (pos < limit) {
        const h = hash4(block, pos, hshift);
        const prev = hash_table[h];
        hash_table[h] = @intCast(pos);

        if (prev != 0xffff_ffff) {
            const cand: usize = @as(usize, prev);
            const dist = pos - cand;
            if (dist > 0 and dist <= MAX_BLOCK_SIZE and
                block[cand] == block[pos] and
                block[cand + 1] == block[pos + 1] and
                block[cand + 2] == block[pos + 2] and
                block[cand + 3] == block[pos + 3])
            {
                let mlen: usize = 4;
                while (pos + mlen < block.len and block[cand + mlen] == block[pos + mlen] and mlen < 65536) {
                    mlen += 1;
                }

                const ll_len = pos - anchor;
                if (ll_len > 0) {
                    try res.literals.appendSlice(alloc, block[anchor..pos]);
                }

                const actual_off: u32 = @intCast(dist);
                const encoded_of = encodeRepeatOffset(actual_off, @intCast(ll_len), repeat_offsets);

                try res.sequences.append(alloc, Sequence {
                    ll: @intCast(ll_len),
                    ml: @intCast(mlen),
                    of: encoded_of,
                });

                pos += mlen;
                anchor = pos;
                continue;
            }
        }
        pos += 1;
    }

    if (anchor < block.len) {
        try res.literals.appendSlice(alloc, block[anchor..]);
    }
    return res;
}

/// Encode `actual_off` into RFC 8878 offset_value (1..3 for repeat offsets, `actual_off + 3` otherwise)
/// and update `repeat_offsets` identically to the decoder.
fn encodeRepeatOffset(actual_off: u32, ll: u32, reps: *[3]u32): u32 {
    if (ll > 0) {
        if (actual_off == reps[0]) {
            return 1;
        }
        if (actual_off == reps[1]) {
            reps[1] = reps[0];
            reps[0] = actual_off;
            return 2;
        }
        if (actual_off == reps[2]) {
            reps[2] = reps[1];
            reps[1] = reps[0];
            reps[0] = actual_off;
            return 3;
        }
    } else {
        if (actual_off == reps[1]) {
            reps[1] = reps[0];
            reps[0] = actual_off;
            return 1;
        }
        if (actual_off == reps[2]) {
            reps[2] = reps[1];
            reps[1] = reps[0];
            reps[0] = actual_off;
            return 2;
        }
        if (reps[0] > 1 and actual_off == reps[0] - 1) {
            reps[2] = reps[1];
            reps[1] = reps[0];
            reps[0] = actual_off;
            return 3;
        }
    }
    reps[2] = reps[1];
    reps[1] = reps[0];
    reps[0] = actual_off;
    return actual_off + 3;
}

// ============================================================================
// Block Encoder (RLE, Raw, and Compressed with Predefined FSE Sequences)
// ============================================================================

/// Check if all bytes in `block` are identical (eligible for 1-byte RLE block).
fn isAllSameByte(block: []const u8): bool {
    if (block.len < 2) { return false; }
    const first = block[0];
    for (b of block[1..]) {
        if (b != first) { return false; }
    }
    return true;
}

/// Encode sequences using RFC 8878 predefined FSE tables into `out`.
fn encodeSequencesPredefined(
    alloc: std.mem.Allocator,
    sequences: []const Sequence,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    try SequencesHeader.writeHeader(
        alloc,
        out,
        @intCast(sequences.len),
        SymbolCompressionMode.predefined,
        SymbolCompressionMode.predefined,
        SymbolCompressionMode.predefined,
    );
    if (sequences.len == 0) {
        return;
    }

    let ll_enc = FseEncodeTable.empty();
    defer ll_enc.deinit(alloc);
    try ll_enc.buildFromDistribution(alloc, &PREDEFINED_LL_DIST, PREDEFINED_LL_ACCURACY_LOG);

    let ml_enc = FseEncodeTable.empty();
    defer ml_enc.deinit(alloc);
    try ml_enc.buildFromDistribution(alloc, &PREDEFINED_ML_DIST, PREDEFINED_ML_ACCURACY_LOG);

    let of_enc = FseEncodeTable.empty();
    defer of_enc.deinit(alloc);
    try of_enc.buildFromDistribution(alloc, &PREDEFINED_OF_DIST, PREDEFINED_OF_ACCURACY_LOG);

    let bw = BitWriter.init();
    defer bw.deinit(alloc);

    // Encode sequences in reverse order (last sequence first) so BitReaderReversed reads them forward
    const last_idx = sequences.len - 1;
    const last_seq = sequences[last_idx];
    const last_ll_c = llToCode(last_seq.ll);
    const last_ml_c = mlToCode(last_seq.ml);
    const last_of_c = ofToCode(last_seq.of);

    // Initialize FSE states on the last sequence
    let ll_state = ll_enc.initState(last_ll_c);
    let ml_state = ml_enc.initState(last_ml_c);
    let of_state = of_enc.initState(last_of_c);

    // Write last sequence's extra bits in reverse of decoder read order (decoder reads OF -> ML -> LL,
    // so writer writes LL -> ML -> OF)
    try writeSeqExtraBits(alloc, &bw, last_seq, last_ll_c, last_ml_c, last_of_c);

    let idx = last_idx;
    while (idx > 0) {
        idx -= 1;
        const seq = sequences[idx];
        const ll_c = llToCode(seq.ll);
        const ml_c = mlToCode(seq.ml);
        const of_c = ofToCode(seq.of);

        // Decoder updates LL -> ML -> OF, so writer encodes OF -> ML -> LL
        of_state = try of_enc.encodeSymbol(alloc, of_state, of_c, &bw);
        ml_state = try ml_enc.encodeSymbol(alloc, ml_state, ml_c, &bw);
        ll_state = try ll_enc.encodeSymbol(alloc, ll_state, ll_c, &bw);

        // Extra bits: LL -> ML -> OF
        try writeSeqExtraBits(alloc, &bw, seq, ll_c, ml_c, of_c);
    }

    // Decoder initializes LL -> OF -> ML, so writer flushes ML -> OF -> LL
    try ml_enc.flushState(alloc, ml_state, &bw);
    try of_enc.flushState(alloc, of_state, &bw);
    try ll_enc.flushState(alloc, ll_state, &bw);

    try bw.finishWithSentinel(alloc);
    try out.appendSlice(alloc, bw.asSlice());
}

fn writeSeqExtraBits(
    alloc: std.mem.Allocator,
    bw: *BitWriter,
    seq: Sequence,
    ll_c: u8,
    ml_c: u8,
    of_c: u8,
): !void {
    const ll_bits = LL_EXTRA_BITS[ll_c];
    if (ll_bits > 0) {
        try bw.writeBits(alloc, @as(u64, seq.ll - LL_BASELINES[ll_c]), ll_bits);
    }
    const ml_bits = ML_EXTRA_BITS[ml_c];
    if (ml_bits > 0) {
        try bw.writeBits(alloc, @as(u64, seq.ml - ML_BASELINES[ml_c]), ml_bits);
    }
    if (of_c > 0) {
        const of_base: u32 = @as(u32, 1) << @as(u5, @intCast(of_c));
        try bw.writeBits(alloc, @as(u64, seq.of - of_base), of_c);
    }
}

/// Compress a single block (`<= 128 KiB`), automatically choosing RLE, Compressed, or Raw
/// so incompressible blocks never expand past raw size.
fn encodeBlock(
    alloc: std.mem.Allocator,
    block: []const u8,
    last_block: bool,
    level: CompressionLevel,
    repeat_offsets: *[3]u32,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    if (block.len == 0) {
        const bh = BlockHeader {
            last_block: last_block,
            block_type: BlockType.raw,
            content_size: 0,
        };
        const hdr_bytes = bh.encode();
        try out.appendSlice(alloc, &hdr_bytes);
        return;
    }

    // 1. Check for pure RLE block
    if (level != CompressionLevel.uncompressed and isAllSameByte(block)) {
        const bh = BlockHeader {
            last_block: last_block,
            block_type: BlockType.rle,
            content_size: @intCast(block.len),
        };
        const hdr_bytes = bh.encode();
        try out.appendSlice(alloc, &hdr_bytes);
        try out.append(alloc, block[0]);
        return;
    }

    // 2. Try LZ77 compressed block if level > uncompressed
    if (level != CompressionLevel.uncompressed and block.len >= 16) {
        let saved_reps = repeat_offsets.*;
        let matches = try generateMatches(alloc, block, level, repeat_offsets);
        defer matches.deinit(alloc);

        if (matches.sequences.items.len > 0) {
            let comp_buf = std.ArrayListUnmanaged(u8).empty;
            defer comp_buf.deinit(alloc);

            // Encode literals section (RLE if all literals identical, else Raw)
            if (matches.literals.items.len > 2 and isAllSameByte(matches.literals.items)) {
                try LiteralsSectionHeader.writeRawOrRleHeader(
                    alloc,
                    &comp_buf,
                    LiteralsBlockType.rle,
                    @intCast(matches.literals.items.len),
                );
                try comp_buf.append(alloc, matches.literals.items[0]);
            } else {
                try LiteralsSectionHeader.writeRawOrRleHeader(
                    alloc,
                    &comp_buf,
                    LiteralsBlockType.raw,
                    @intCast(matches.literals.items.len),
                );
                try comp_buf.appendSlice(alloc, matches.literals.items);
            }

            // Encode sequences section with predefined FSE tables
            try encodeSequencesPredefined(alloc, matches.sequences.items, &comp_buf);

            // Only emit compressed block if strictly smaller than raw block
            if (comp_buf.items.len < block.len) {
                const bh = BlockHeader {
                    last_block: last_block,
                    block_type: BlockType.compressed,
                    content_size: @intCast(comp_buf.items.len),
                };
                const hdr_bytes = bh.encode();
                try out.appendSlice(alloc, &hdr_bytes);
                try out.appendSlice(alloc, comp_buf.items);
                return;
            }
        }
        // Revert repeat offsets if falling back to raw
        repeat_offsets.* = saved_reps;
    }

    // 3. Raw block fallback
    const bh = BlockHeader {
        last_block: last_block,
        block_type: BlockType.raw,
        content_size: @intCast(block.len),
    };
    const hdr_bytes = bh.encode();
    try out.appendSlice(alloc, &hdr_bytes);
    try out.appendSlice(alloc, block);
}

// ============================================================================
// FrameCompressor & Top-Level Compression Functions
// ============================================================================

/// High-level Zstandard Frame Compressor (mirrors `ruzstd::encoding::FrameCompressor`).
pub struct FrameCompressor {
    level: CompressionLevel,
    write_checksum: bool,
    write_content_size: bool,

    pub static fn init(level: CompressionLevel): FrameCompressor {
        return FrameCompressor {
            level: level,
            write_checksum: true,
            write_content_size: true,
        };
    }

    pub fn withChecksum(enable: bool): FrameCompressor {
        return FrameCompressor {
            level: _.level,
            write_checksum: enable,
            write_content_size: _.write_content_size,
        };
    }

    pub fn withContentSize(enable: bool): FrameCompressor {
        return FrameCompressor {
            level: _.level,
            write_checksum: _.write_checksum,
            write_content_size: enable,
        };
    }

    /// Compress `input` into a complete RFC 8878 Zstandard frame.
    pub fn compress(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        const cs_opt: u64? = if (_.write_content_size) @as(u64, input.len) else null;
        const win_sz: u64 = if (input.len > MAX_BLOCK_SIZE) MAX_BLOCK_SIZE else if (input.len < 1024) 1024 else @as(u64, input.len);
        try writeFrameHeader(alloc, &out, cs_opt, win_sz, null, _.write_checksum);

        let repeat_offsets: [3]u32 = [1, 4, 8];

        if (input.len == 0) {
            try encodeBlock(alloc, "", true, _.level, &repeat_offsets, &out);
        } else {
            let pos: usize = 0;
            while (pos < input.len) {
                const rem = input.len - pos;
                const chunk_len = if (rem > MAX_BLOCK_SIZE) MAX_BLOCK_SIZE else rem;
                const is_last = (pos + chunk_len >= input.len);
                try encodeBlock(alloc, input[pos..pos + chunk_len], is_last, _.level, &repeat_offsets, &out);
                pos += chunk_len;
            }
        }

        if (_.write_checksum) {
            const csum32: u32 = @truncate(std.hash.XxHash64.hash(0, input));
            try out.append(alloc, @intCast(csum32 & 0xff));
            try out.append(alloc, @intCast((csum32 >> 8) & 0xff));
            try out.append(alloc, @intCast((csum32 >> 16) & 0xff));
            try out.append(alloc, @intCast((csum32 >> 24) & 0xff));
        }

        return try out.toOwnedSlice(alloc);
    }
}

/// Compress `input` into a Zstandard frame using the specified `CompressionLevel`.
pub fn compressToVec(alloc: std.mem.Allocator, input: []const u8, level: CompressionLevel): ![]u8 {
    const fc = FrameCompressor.init(level);
    return try fc.compress(alloc, input);
}

/// Write a Zstandard skippable frame wrapping arbitrary user metadata `payload`.
pub fn writeSkippableFrame(alloc: std.mem.Allocator, magic_variant: u4, payload: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    const magic: u32 = 0x184D_2A50 | @as(u32, magic_variant);
    try out.append(alloc, @intCast(magic & 0xff));
    try out.append(alloc, @intCast((magic >> 8) & 0xff));
    try out.append(alloc, @intCast((magic >> 16) & 0xff));
    try out.append(alloc, @intCast((magic >> 24) & 0xff));
    const sz: u32 = @intCast(payload.len);
    try out.append(alloc, @intCast(sz & 0xff));
    try out.append(alloc, @intCast((sz >> 8) & 0xff));
    try out.append(alloc, @intCast((sz >> 16) & 0xff));
    try out.append(alloc, @intCast((sz >> 24) & 0xff));
    try out.appendSlice(alloc, payload);
    return try out.toOwnedSlice(alloc);
}
