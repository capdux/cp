// Block-level DEFLATE compression (Stored, Fixed Huffman, Dynamic Huffman) and DeflateState.
// Ported 1:1 from crates.io/deflate@1.0.0 src/stored_block.rs, src/encoder_state.rs, src/deflate_state.rs, and src/compress.rs.

import { LsbWriter } from "./bitstream.cp";
import {
    HuffmanTable,
    NUM_LITERALS_AND_LENGTHS,
    NUM_DISTANCE_CODES,
    END_OF_BLOCK_POSITION,
    MAX_CODE_LENGTH,
} from "./huffman_table.cp";
import {
    BlockType,
    genHuffmanLengths,
    buildDynamicBlockHeader,
    selectBestBlockType,
} from "./huffman_lengths.cp";
import { LZValue, DynamicWriter } from "./lzvalue.cp";
import { ChainedHashTable, InputBuffer, WINDOW_SIZE } from "./chained_hash_table.cp";
import { CompressionOptions } from "./compression_options.cp";
import { lz77CompressBlock, ProcessStatus } from "./lz77.cp";

const std = @import("std");

/// Stored block constants (`deflate::stored_block`).
pub const STORED_FIRST_BYTE_FINAL: u8 = 0b0000_0001;
pub const MAX_STORED_BLOCK_LENGTH: usize = 32767;

/// RFC 1951 2-bit BTYPE field (`deflate::encoder_state::BType`).
pub enum BType {
    NoCompression,
    FixedHuffman,
    DynamicHuffman,

    pub fn toBits(): u16 {
        switch (_) {
            BType.NoCompression => return 0b00,
            BType.FixedHuffman => return 0b01,
            BType.DynamicHuffman => return 0b10,
        }
    }
}

/// Flush mode for streaming compression (`deflate::compress::Flush`).
pub enum Flush {
    None,
    Sync,
    Finish,
}

/// Low-level encoder state holding the active Huffman tables and LSB bitstream writer (`deflate::encoder_state::EncoderState`).
pub struct EncoderState {
    pub huffman_table: HuffmanTable,
    pub writer: LsbWriter,

    pub static fn fixed(allocator: std.mem.Allocator): EncoderState {
        return EncoderState {
            huffman_table: HuffmanTable.fixed(),
            writer: LsbWriter.init(allocator),
        };
    }

    pub static fn empty(allocator: std.mem.Allocator): EncoderState {
        return EncoderState {
            huffman_table: HuffmanTable.empty(),
            writer: LsbWriter.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.writer.deinit();
    }

    pub fn reset(*_) {
        _.writer.clear();
        _.huffman_table.setFixed();
    }

    pub fn writeStartOfBlock(*_, final_block: bool, btype: BType): !void {
        const bfinal: u16 = if (final_block) 1 else 0;
        const hdr: u16 = bfinal | (btype.toBits() << 1);
        try _.writer.writeBits(hdr, 3);
    }

    pub fn writeEndOfBlock(*_): !void {
        const eob = _.huffman_table.getEndOfBlock();
        try _.writer.writeBits(eob.code, eob.length);
    }

    pub fn writeLiteral(*_, value: u8): !void {
        const c = _.huffman_table.getLiteral(value);
        try _.writer.writeBits(c.code, c.length);
    }

    pub fn writeLengthDistance(*_, length: u16, distance: u16): !void {
        const bits = _.huffman_table.getLengthDistance(length, distance);
        try _.writer.writeBits(bits.length_code.code, bits.length_code.length);
        if (bits.length_extra.length > 0) {
            try _.writer.writeBits(bits.length_extra.code, bits.length_extra.length);
        }
        try _.writer.writeBits(bits.distance_code.code, bits.distance_code.length);
        if (bits.distance_extra.length > 0) {
            try _.writer.writeBits(bits.distance_extra.code, bits.distance_extra.length);
        }
    }

    pub fn flush(*_): !void {
        try _.writer.flushRaw();
    }
}

/// Emit a 3-bit stored block header (`BFINAL | 0b00`) and byte-align (`write_stored_header`).
pub fn writeStoredHeader(writer: *LsbWriter, final_block: bool): !void {
    const hdr: u16 = if (final_block) 0b001 else 0b000;
    try writer.writeBits(hdr, 3);
    try writer.flushRaw();
}

/// Emit a single uncompressed stored block (up to 65535 bytes) into `writer` (`compress_block_stored`).
pub fn writeStoredBlock(writer: *LsbWriter, input: []const u8, final_block: bool): !void {
    try writeStoredHeader(writer, final_block);
    const len16: u16 = @intCast(input.len);
    const nlen16: u16 = ~len16;
    try writer.writeU16Le(len16);
    try writer.writeU16Le(nlen16);
    if (input.len > 0) {
        try writer.writeRawSlice(input);
    }
}

/// Compress an arbitrary byte slice as one or more RFC 1951 Stored (uncompressed) blocks (`compress_data_stored`).
pub fn compressDataStored(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let w = LsbWriter.init(allocator);
    errdefer w.deinit();
    if (input.len == 0) {
        try writeStoredBlock(&w, input, true);
        return try w.toOwnedSlice();
    }
    let pos: usize = 0;
    while (pos < input.len) {
        const take = @min(MAX_STORED_BLOCK_LENGTH, input.len - pos);
        const is_final = (pos + take) >= input.len;
        try writeStoredBlock(&w, input[pos .. pos + take], is_final);
        pos += take;
    }
    return try w.toOwnedSlice();
}

/// Flush a slice of `LZValue` tokens into `EncoderState`'s bitstream using its active `HuffmanTable` (`flush_to_bitstream`).
pub fn flushToBitstream(buffer: []const LZValue, state: *EncoderState): !void {
    for (val of buffer) {
        if (val.isLiteral()) {
            try state.writeLiteral(val.literalByte());
        } else {
            try state.writeLengthDistance(val.actualLength(), val.matchDistance());
        }
    }
    try state.writeEndOfBlock();
}

/// Compress `input` into a single Fixed Huffman DEFLATE block (`compress_data_fixed`).
pub fn compressDataFixed(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let ht = try ChainedHashTable.init(allocator);
    defer ht.deinit();
    let dw = DynamicWriter.init(allocator);
    defer dw.deinit();
    let enc = EncoderState.fixed(allocator);
    errdefer enc.deinit();

    if (input.len == 0) {
        try enc.writeStartOfBlock(true, BType.FixedHuffman);
        try enc.writeEndOfBlock();
        return try enc.writer.toOwnedSlice();
    }

    let pos: usize = 0;
    while (pos < input.len) {
        dw.clear();
        const res = try lz77CompressBlock(input, pos, input.len, &ht, &dw, CompressionOptions.default());
        const next_pos = pos + res.bytes_processed;
        const is_final = next_pos >= input.len;
        try enc.writeStartOfBlock(is_final, BType.FixedHuffman);
        try flushToBitstream(dw.getBuffer(), &enc);
        pos = next_pos;
    }
    return try enc.writer.toOwnedSlice();
}

/// Emit a single buffered block from `dw` choosing the smallest of Stored, Fixed, or Dynamic Huffman.
pub fn flushDynamicBlock(
    allocator: std.mem.Allocator,
    dw: *DynamicWriter,
    raw_block_slice: []const u8,
    enc: *EncoderState,
    final_block: bool,
): !void {
    if (dw.isEmpty()) {
        enc.huffman_table.setFixed();
        try enc.writeStartOfBlock(final_block, BType.FixedHuffman);
        try enc.writeEndOfBlock();
        return;
    }

    // Ensure End-Of-Block symbol 256 has frequency >= 1
    dw.literal_frequencies[END_OF_BLOCK_POSITION] = 1;

    // Ensure at least one distance code is present (RFC 1951 allows 1 unused dist code with length 1)
    let has_dist = false;
    for (df of dw.distance_frequencies) {
        if (df > 0) {
            has_dist = true;
            break;
        }
    }
    if (!has_dist) {
        dw.distance_frequencies[0] = 1;
    }

    let lit_lengths: [NUM_LITERALS_AND_LENGTHS]u8 = undefined;
    let dist_lengths: [NUM_DISTANCE_CODES]u8 = undefined;
    genHuffmanLengths(dw.literal_frequencies[0..], @intCast(MAX_CODE_LENGTH), lit_lengths[0..]);
    genHuffmanLengths(dw.distance_frequencies[0..], @intCast(MAX_CODE_LENGTH), dist_lengths[0..]);

    let dyn_hdr = try buildDynamicBlockHeader(allocator, lit_lengths[0..], dist_lengths[0..]);
    defer dyn_hdr.deinit();

    const chosen = selectBestBlockType(
        raw_block_slice.len,
        enc.writer.pendingBitCount(),
        dw.literal_frequencies[0..],
        dw.distance_frequencies[0..],
        lit_lengths[0..],
        dist_lengths[0..],
        dyn_hdr.header_bits,
    );

    switch (chosen) {
        BlockType.Stored => {
            try writeStoredBlock(&enc.writer, raw_block_slice, final_block);
        },
        BlockType.Fixed => {
            enc.huffman_table.setFixed();
            try enc.writeStartOfBlock(final_block, BType.FixedHuffman);
            try flushToBitstream(dw.getBuffer(), enc);
        },
        BlockType.Dynamic => {
            enc.huffman_table.updateFromLengths(lit_lengths[0..], dist_lengths[0..]);
            try enc.writeStartOfBlock(final_block, BType.DynamicHuffman);
            try dyn_hdr.writeTo(&enc.writer);
            try flushToBitstream(dw.getBuffer(), enc);
        },
    }
}

/// Complete streaming DEFLATE compressor state (`deflate::deflate_state::DeflateState`).
pub struct DeflateState {
    pub allocator: std.mem.Allocator,
    pub options: CompressionOptions,
    pub hash_table: ChainedHashTable,
    pub input_buffer: InputBuffer,
    pub lz_writer: DynamicWriter,
    pub encoder_state: EncoderState,
    pub window_pos: usize,
    pub block_start_pos: usize,
    pub finished: bool,

    pub static fn init(allocator: std.mem.Allocator, options: CompressionOptions): !DeflateState {
        let ht = try ChainedHashTable.init(allocator);
        return DeflateState {
            allocator: allocator,
            options: options,
            hash_table: ht,
            input_buffer: InputBuffer.init(allocator),
            lz_writer: DynamicWriter.init(allocator),
            encoder_state: EncoderState.fixed(allocator),
            window_pos: 0,
            block_start_pos: 0,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        _.hash_table.deinit();
        _.input_buffer.deinit();
        _.lz_writer.deinit();
        _.encoder_state.deinit();
    }

    pub fn reset(*_) {
        _.hash_table.reset();
        _.input_buffer.clear();
        _.lz_writer.clear();
        _.encoder_state.reset();
        _.window_pos = 0;
        _.block_start_pos = 0;
        _.finished = false;
    }

    /// Feed input bytes into the streaming compressor, flushing full blocks as needed.
    pub fn compress(*_, input: []const u8, flush_mode: Flush): !void {
        if (_.finished) return;
        let rem = input;

        while (rem.len > 0 or flush_mode != Flush.None) {
            if (rem.len > 0) {
                rem = try _.input_buffer.addData(rem);
            }

            const buf_slice = _.input_buffer.slice();
            const is_last_input = (rem.len == 0);
            const should_flush_now = is_last_input and (flush_mode != Flush.None);

            // Process available bytes if we have enough lookahead or are flushing
            if (_.window_pos < buf_slice.len) {
                const limit = if (should_flush_now) buf_slice.len else (if (buf_slice.len > 262) (buf_slice.len - 262) else _.window_pos);
                if (limit > _.window_pos) {
                    const res = try lz77CompressBlock(
                        buf_slice,
                        _.window_pos,
                        limit,
                        &_.hash_table,
                        &_.lz_writer,
                        _.options,
                    );
                    _.window_pos += res.bytes_processed;

                    if (res.status == ProcessStatus.BufferFull) {
                        const raw_slice = buf_slice[_.block_start_pos.._.window_pos];
                        const is_final = (flush_mode == Flush.Finish and is_last_input and _.window_pos >= buf_slice.len);
                        try flushDynamicBlock(_.allocator, &_.lz_writer, raw_slice, &_.encoder_state, is_final);
                        _.lz_writer.clear();
                        _.block_start_pos = _.window_pos;
                        if (is_final) {
                            try _.encoder_state.flush();
                            _.finished = true;
                            return;
                        }
                    }
                }
            }

            // Slide window if we've advanced past 32KB and no pending tokens span the old half
            if (_.block_start_pos >= WINDOW_SIZE) {
                const slide_amt = WINDOW_SIZE;
                * = _.input_buffer.slide(slide_amt);
                _.hash_table.slide(slide_amt);
                _.window_pos -= slide_amt;
                _.block_start_pos -= slide_amt;
            }

            if (should_flush_now) {
                const final_slice = _.input_buffer.slice()[_.block_start_pos.._.window_pos];
                const is_final = (flush_mode == Flush.Finish);
                if (!_.lz_writer.isEmpty() or is_final) {
                    try flushDynamicBlock(_.allocator, &_.lz_writer, final_slice, &_.encoder_state, is_final);
                    _.lz_writer.clear();
                    _.block_start_pos = _.window_pos;
                }
                if (flush_mode == Flush.Sync) {
                    // Emit empty stored block to achieve byte alignment for Z_SYNC_FLUSH
                    try writeStoredBlock(&_.encoder_state.writer, &.{}, false);
                } else if (flush_mode == Flush.Finish) {
                    try _.encoder_state.flush();
                    _.finished = true;
                }
                break;
            }

            if (rem.len == 0) break;
        }
    }

    pub fn outputBytes(): []const u8 {
        return _.encoder_state.writer.bytes();
    }

    pub fn takeOutput(*_): ![]u8 {
        return try _.encoder_state.writer.toOwnedSlice();
    }
}
