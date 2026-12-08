// RFC 8878 Zstandard FrameHeader, BlockDecoder, FrameDecoder, and StreamingDecoder.
// Mirrors crates.io/ruzstd/src/decoding/{frame,frame_decoder,block_decoder,literals_section_decoder,sequence_section_decoder,sequence_execution,streaming_decoder}.rs.

const std = @import("std");
import { BitReaderReversed, ByteCursor } from "./bit_io.cp";
import {
    ZSTD_MAGIC_NUMBER,
    SKIPPABLE_MAGIC_LOW,
    SKIPPABLE_MAGIC_HIGH,
    MAX_BLOCK_SIZE,
    MAX_WINDOW_SIZE,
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
} from "./blocks.cp";
import {
    FseTable,
    FseDecoder,
    FSE_LL_MAX_ACCURACY_LOG,
    FSE_ML_MAX_ACCURACY_LOG,
    FSE_OF_MAX_ACCURACY_LOG,
} from "./fse.cp";
import { DecodeBuffer, DecoderScratch } from "./ringbuffer.cp";
import { ZstdDictionary } from "./dictionary.cp";

// ============================================================================
// Frame Header (RFC 8878 Section 3.1.1.1)
// ============================================================================

/// Parsed Zstandard Frame Header.
pub struct FrameHeader {
    window_size: u64,
    content_size: u64?,
    dictionary_id: u32?,
    has_checksum: bool,
    single_segment: bool,
    header_bytes: usize,

    pub static fn parse(src: []const u8): !FrameHeader {
        if (src.len < 5) {
            return error.NotEnoughBytes;
        }
        let cur = ByteCursor.init(src);
        const magic = try cur.readU32Le();
        if (magic != ZSTD_MAGIC_NUMBER) {
            return error.BadMagicNumber;
        }

        const fhd = try cur.readByte();
        if ((fhd & 0x08) != 0) {
            return error.ReservedBitSet;
        }
        const dict_id_flag: u8 = fhd & 0x03;
        const has_checksum = (fhd & 0x04) != 0;
        const single_segment = (fhd & 0x20) != 0;
        const fcs_flag: u8 = (fhd >> 6) & 0x03;

        let window_size: u64 = 0;
        if (!single_segment) {
            const wd = try cur.readByte();
            const exponent: u6 = @intCast((wd >> 3) & 0x1f);
            const mantissa: u64 = @as(u64, wd & 0x07);
            const window_base: u64 = @as(u64, 1) << (10 + exponent);
            const window_add: u64 = (window_base / 8) * mantissa;
            window_size = window_base + window_add;
        }

        let dict_id: u32? = null;
        switch (dict_id_flag) {
            0 => {},
            1 => dict_id = @as(u32, try cur.readByte()),
            2 => dict_id = @as(u32, try cur.readU16Le()),
            3 => dict_id = try cur.readU32Le(),
            else => {},
        }

        let content_size: u64? = null;
        switch (fcs_flag) {
            0 => {
                if (single_segment) {
                    content_size = @as(u64, try cur.readByte());
                }
            },
            1 => {
                content_size = @as(u64, try cur.readU16Le()) + 256;
            },
            2 => {
                content_size = @as(u64, try cur.readU32Le());
            },
            3 => {
                content_size = try cur.readU64Le();
            },
            else => {},
        }

        if (single_segment) {
            window_size = content_size orelse return error.SingleSegmentWithoutContentSize;
        }
        if (window_size > MAX_WINDOW_SIZE) {
            return error.WindowSizeTooLarge;
        }

        return FrameHeader {
            window_size: window_size,
            content_size: content_size,
            dictionary_id: dict_id,
            has_checksum: has_checksum,
            single_segment: single_segment,
            header_bytes: cur.pos,
        };
    }
}

/// Check if `src` starts with the standard Zstandard magic number (`0xFD2FB528`).
pub fn isZstdFrame(src: []const u8): bool {
    if (src.len < 4) { return false; }
    const m: u32 = @as(u32, src[0]) | (@as(u32, src[1]) << 8) | (@as(u32, src[2]) << 16) | (@as(u32, src[3]) << 24);
    return m == ZSTD_MAGIC_NUMBER;
}

/// Check if `src` starts with a Zstandard skippable frame magic (`0x184D2A50..=0x184D2A5F`).
pub fn isSkippableFrame(src: []const u8): bool {
    if (src.len < 4) { return false; }
    const m: u32 = @as(u32, src[0]) | (@as(u32, src[1]) << 8) | (@as(u32, src[2]) << 16) | (@as(u32, src[3]) << 24);
    return m >= SKIPPABLE_MAGIC_LOW and m <= SKIPPABLE_MAGIC_HIGH;
}

// ============================================================================
// Literals & Sequences Section Decoders
// ============================================================================

/// Decode a Compressed Block's literals section into `scratch.literals_buf`.
/// Returns total bytes consumed from `block_data`.
pub fn decodeLiteralsSection(
    alloc: std.mem.Allocator,
    block_data: []const u8,
    scratch: *DecoderScratch,
): !usize {
    const hdr = try LiteralsSectionHeader.parse(block_data);
    let pos: usize = @as(usize, hdr.header_bytes);
    scratch.literals_buf.clearRetainingCapacity();

    switch (hdr.block_type) {
        LiteralsBlockType.raw => {
            const sz: usize = @as(usize, hdr.regenerated_size);
            if (pos + sz > block_data.len) {
                return error.NotEnoughBytes;
            }
            try scratch.literals_buf.appendSlice(alloc, block_data[pos..pos + sz]);
            return pos + sz;
        },
        LiteralsBlockType.rle => {
            if (pos + 1 > block_data.len) {
                return error.NotEnoughBytes;
            }
            const b = block_data[pos];
            try scratch.literals_buf.appendNTimes(alloc, b, @as(usize, hdr.regenerated_size));
            return pos + 1;
        },
        LiteralsBlockType.compressed, LiteralsBlockType.treeless => {
            const comp_sz: usize = @as(usize, hdr.compressed_size orelse return error.InvalidHeader);
            if (pos + comp_sz > block_data.len) {
                return error.CompressedSizeExceedsBlock;
            }
            const section_end = pos + comp_sz;

            if (hdr.block_type == LiteralsBlockType.compressed) {
                const tree_bytes = try scratch.huf_table.buildFromHeader(alloc, block_data[pos..section_end]);
                pos += tree_bytes;
            } else {
                if (!scratch.huf_table.isInitialized()) {
                    return error.MissingHuffmanTable;
                }
            }

            const stream_data = block_data[pos..section_end];
            if (hdr.num_streams == 1) {
                try scratch.huf_table.decodeSingleStream(alloc, stream_data, &scratch.literals_buf);
            } else {
                try scratch.huf_table.decodeFourStreams(alloc, stream_data, &scratch.literals_buf);
            }

            if (scratch.literals_buf.items.len != @as(usize, hdr.regenerated_size)) {
                return error.RegeneratedSizeMismatch;
            }
            return section_end;
        },
    }
}

/// Decode a Compressed Block's sequences section into `scratch.sequences`.
pub fn decodeSequencesSection(
    alloc: std.mem.Allocator,
    seq_data: []const u8,
    scratch: *DecoderScratch,
): !void {
    scratch.sequences.clearRetainingCapacity();
    if (seq_data.len == 0) {
        return error.NotEnoughBytes;
    }
    const hdr = try SequencesHeader.parse(seq_data);
    if (hdr.num_sequences == 0) {
        return;
    }

    let pos: usize = hdr.header_bytes;

    // 1. Setup LL FSE table
    pos += try setupSequenceTable(alloc, seq_data[pos..], hdr.ll_mode, &scratch.ll_table, 0);
    // 2. Setup OF FSE table
    pos += try setupSequenceTable(alloc, seq_data[pos..], hdr.of_mode, &scratch.of_table, 1);
    // 3. Setup ML FSE table
    pos += try setupSequenceTable(alloc, seq_data[pos..], hdr.ml_mode, &scratch.ml_table, 2);

    if (pos >= seq_data.len) {
        return error.NotEnoughBytes;
    }

    let br = try BitReaderReversed.init(seq_data[pos..]);
    let ll_dec = try FseDecoder.init(&scratch.ll_table, &br);
    let of_dec = try FseDecoder.init(&scratch.of_table, &br);
    let ml_dec = try FseDecoder.init(&scratch.ml_table, &br);

    try scratch.sequences.ensureUnusedCapacity(alloc, @as(usize, hdr.num_sequences));

    let i: u32 = 0;
    while (i < hdr.num_sequences) {
        const ll_code = ll_dec.peekSymbol(&scratch.ll_table);
        const of_code = of_dec.peekSymbol(&scratch.of_table);
        const ml_code = ml_dec.peekSymbol(&scratch.ml_table);

        if (ll_code > 35) { return error.InvalidLlCode; }
        if (ml_code > 52) { return error.InvalidMlCode; }
        if (of_code > 31) { return error.InvalidOffsetCode; }

        // Read extra bits in exact RFC 8878 order: OF -> ML -> LL
        const of_extra = if (of_code == 0) 0 else try br.getBitsU32(of_code);
        const of_val: u32 = (@as(u32, 1) << @as(u5, @intCast(of_code))) + of_extra;

        const ml_bits = ML_EXTRA_BITS[ml_code];
        const ml_extra = if (ml_bits == 0) 0 else try br.getBitsU32(ml_bits);
        const ml_val: u32 = ML_BASELINES[ml_code] + ml_extra;

        const ll_bits = LL_EXTRA_BITS[ll_code];
        const ll_extra = if (ll_bits == 0) 0 else try br.getBitsU32(ll_bits);
        const ll_val: u32 = LL_BASELINES[ll_code] + ll_extra;

        try scratch.sequences.append(alloc, Sequence {
            ll: ll_val,
            ml: ml_val,
            of: of_val,
        });

        // Update FSE states for all sequences except the last one (order: LL -> ML -> OF)
        if (i + 1 < hdr.num_sequences) {
            try ll_dec.updateState(&scratch.ll_table, &br);
            try ml_dec.updateState(&scratch.ml_table, &br);
            try of_dec.updateState(&scratch.of_table, &br);
        }
        i += 1;
    }
}

fn setupSequenceTable(
    alloc: std.mem.Allocator,
    src: []const u8,
    mode: SymbolCompressionMode,
    table: *FseTable,
    kind: u8, // 0=LL, 1=OF, 2=ML
): !usize {
    switch (mode) {
        SymbolCompressionMode.predefined => {
            if (kind == 0) {
                try table.buildPredefinedLL(alloc);
            } else if (kind == 1) {
                try table.buildPredefinedOF(alloc);
            } else {
                try table.buildPredefinedML(alloc);
            }
            return 0;
        },
        SymbolCompressionMode.rle => {
            if (src.len == 0) { return error.NotEnoughBytes; }
            try table.buildRle(alloc, src[0]);
            return 1;
        },
        SymbolCompressionMode.fse_compressed => {
            const max_sym: usize = if (kind == 0) 35 else if (kind == 1) 31 else 52;
            const max_log: u8 = if (kind == 0) FSE_LL_MAX_ACCURACY_LOG else if (kind == 1) FSE_OF_MAX_ACCURACY_LOG else FSE_ML_MAX_ACCURACY_LOG;
            return try table.buildFromHeader(alloc, src, max_sym, max_log);
        },
        SymbolCompressionMode.repeat => {
            if (!table.isInitialized()) {
                return error.MissingRepeatTable;
            }
            return 0;
        },
    }
}

/// Execute decoded sequences against `scratch.literals_buf` into `decode_buf`.
pub fn executeSequences(
    alloc: std.mem.Allocator,
    scratch: *DecoderScratch,
    decode_buf: *DecodeBuffer,
): !void {
    const lits = scratch.literals_buf.items;
    let lit_pos: usize = 0;

    for (seq of scratch.sequences.items) {
        const ll_len: usize = @as(usize, seq.ll);
        if (lit_pos + ll_len > lits.len) {
            return error.LiteralsExhausted;
        }
        if (ll_len > 0) {
            try decode_buf.push(alloc, lits[lit_pos..lit_pos + ll_len]);
            lit_pos += ll_len;
        }
        const actual_offset = try scratch.resolveOffset(seq.of, seq.ll);
        try decode_buf.repeat(alloc, @as(usize, actual_offset), @as(usize, seq.ml));
    }

    // Trailing literals after the last sequence
    if (lit_pos < lits.len) {
        try decode_buf.push(alloc, lits[lit_pos..]);
    }
}

// ============================================================================
// FrameDecoder & StreamingDecoder
// ============================================================================

/// Stateful RFC 8878 Zstandard frame decoder supporting raw, RLE, and compressed blocks,
/// skippable frames, dictionaries, and XXH64 content checksum verification.
pub struct FrameDecoder {
    header: FrameHeader?,
    scratch: DecoderScratch,
    decode_buf: DecodeBuffer,
    dict: ZstdDictionary?,
    finished: bool,

    pub static fn init(): FrameDecoder {
        return FrameDecoder {
            header: null,
            scratch: DecoderScratch.init(),
            decode_buf: DecodeBuffer.init(MAX_BLOCK_SIZE, false),
            dict: null,
            finished: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scratch.deinit(alloc);
        _.decode_buf.deinit(alloc);
        if (_.dict != null) {
            _.dict.?.deinit(alloc);
            _.dict = null;
        }
    }

    /// Attach a dictionary (formatted or raw) for decoding dictionary-compressed frames.
    pub fn setDictionary(*_, alloc: std.mem.Allocator, raw_dict: []const u8): !void {
        if (_.dict != null) {
            _.dict.?.deinit(alloc);
            _.dict = null;
        }
        _.dict = try ZstdDictionary.parse(alloc, raw_dict);
    }

    /// Decode a single complete Zstandard frame starting at `src`, returning bytes consumed from `src`.
    pub fn decodeFrame(*_, alloc: std.mem.Allocator, src: []const u8): !usize {
        // Handle skippable frame transparently
        if (isSkippableFrame(src)) {
            if (src.len < 8) { return error.SkippableFrameTooShort; }
            const skip_sz: usize = @as(usize, src[4]) |
                (@as(usize, src[5]) << 8) |
                (@as(usize, src[6]) << 16) |
                (@as(usize, src[7]) << 24);
            if (8 + skip_sz > src.len) { return error.SkippableFrameTooShort; }
            _.finished = true;
            return 8 + skip_sz;
        }

        const hdr = try FrameHeader.parse(src);
        _.header = hdr;
        _.finished = false;
        _.scratch.reset();

        let dict_content: []const u8 = "";
        if (d := _.dict) {
            if (req_id := hdr.dictionary_id) {
                if (d.is_formatted and d.id != req_id) {
                    return error.IdMismatch;
                }
            }
            try d.applyToScratch(alloc, &_.scratch);
            dict_content = d.contentSlice();
        }

        _.decode_buf.reset(@intCast(hdr.window_size), hdr.has_checksum, dict_content);

        let pos: usize = hdr.header_bytes;
        while (true) {
            if (pos + 3 > src.len) {
                return error.UnexpectedEof;
            }
            const bh = try BlockHeader.parse(src[pos..]);
            pos += 3;

            const payload_len = bh.compressedPayloadSize();
            if (pos + payload_len > src.len) {
                return error.UnexpectedEof;
            }
            const payload = src[pos..pos + payload_len];
            pos += payload_len;

            switch (bh.block_type) {
                BlockType.raw => {
                    try _.decode_buf.push(alloc, payload);
                },
                BlockType.rle => {
                    try _.decode_buf.pushRepeated(alloc, payload[0], @as(usize, bh.content_size));
                },
                BlockType.compressed => {
                    const lit_consumed = try decodeLiteralsSection(alloc, payload, &_.scratch);
                    try decodeSequencesSection(alloc, payload[lit_consumed..], &_.scratch);
                    try executeSequences(alloc, &_.scratch, &_.decode_buf);
                },
                BlockType.reserved => return error.ReservedBlockType,
            }

            if (bh.last_block) {
                break;
            }
        }

        if (hdr.has_checksum) {
            if (pos + 4 > src.len) {
                return error.UnexpectedEof;
            }
            const expected_csum: u32 = @as(u32, src[pos]) |
                (@as(u32, src[pos + 1]) << 8) |
                (@as(u32, src[pos + 2]) << 16) |
                (@as(u32, src[pos + 3]) << 24);
            pos += 4;
            const actual_csum = _.decode_buf.checksum32();
            if (actual_csum != expected_csum) {
                return error.ChecksumMismatch;
            }
        }

        if (expected_sz := hdr.content_size) {
            if (_.decode_buf.totalDecoded() != expected_sz) {
                return error.ContentSizeMismatch;
            }
        }

        _.finished = true;
        return pos;
    }

    pub fn isFinished(): bool { return _.finished; }

    pub fn read(*_, dst: []u8): usize {
        return _.decode_buf.read(dst);
    }

    pub fn decodedBytes(): []const u8 {
        return _.decode_buf.allBytes();
    }
}

/// Streaming reader wrapper around `FrameDecoder` supporting multi-frame Zstd concatenation.
pub struct StreamingDecoder {
    input: []const u8,
    input_pos: usize,
    frame_dec: FrameDecoder,
    frame_active: bool,

    pub static fn init(input: []const u8): StreamingDecoder {
        return StreamingDecoder {
            input: input,
            input_pos: 0,
            frame_dec: FrameDecoder.init(),
            frame_active: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.frame_dec.deinit(alloc);
    }

    pub fn setDictionary(*_, alloc: std.mem.Allocator, raw_dict: []const u8): !void {
        try _.frame_dec.setDictionary(alloc, raw_dict);
    }

    /// Pull up to `dst.len` decompressed bytes, automatically advancing across concatenated frames.
    pub fn read(*_, alloc: std.mem.Allocator, dst: []u8): !usize {
        if (dst.len == 0) { return 0; }
        let written: usize = 0;
        while (written < dst.len) {
            if (_.frame_active and _.frame_dec.decode_buf.unreadLen() > 0) {
                const n = _.frame_dec.read(dst[written..]);
                written += n;
                continue;
            }
            if (_.input_pos >= _.input.len) {
                break;
            }
            const consumed = try _.frame_dec.decodeFrame(alloc, _.input[_.input_pos..]);
            _.input_pos += consumed;
            _.frame_active = true;
        }
        return written;
    }
}

/// Decompress one or more concatenated Zstandard frames into an owned byte slice.
pub fn decompressToVec(alloc: std.mem.Allocator, compressed: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let decoder = FrameDecoder.init();
    defer decoder.deinit(alloc);

    let pos: usize = 0;
    while (pos < compressed.len) {
        const consumed = try decoder.decodeFrame(alloc, compressed[pos..]);
        pos += consumed;
        try out.appendSlice(alloc, decoder.decodedBytes());
    }
    return try out.toOwnedSlice(alloc);
}

/// Decompress a Zstandard frame using an explicit dictionary into an owned byte slice.
pub fn decompressWithDict(alloc: std.mem.Allocator, compressed: []const u8, raw_dict: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let decoder = FrameDecoder.init();
    defer decoder.deinit(alloc);
    try decoder.setDictionary(alloc, raw_dict);

    let pos: usize = 0;
    while (pos < compressed.len) {
        const consumed = try decoder.decodeFrame(alloc, compressed[pos..]);
        pos += consumed;
        try out.appendSlice(alloc, decoder.decodedBytes());
    }
    return try out.toOwnedSlice(alloc);
}
